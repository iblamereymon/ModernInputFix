#pragma once
#include "camera_flow_contract.h"
#include "patch_transaction.h"
#include <atomic>
namespace mif {
// Process-lifetime cells. Retirement never destroys cells that foreign code may
// have observed, including transactions whose cleanup could not be certified.
struct CameraSiteLifecycle {
    std::array<PatchWord,2> words{};
    std::size_t count=0,index=0;
    alignas(4) std::atomic<float> horizontal{0},vertical{0};
    CameraPath path=CameraPath::ScalarOnly;
    bool externalScalar=false,active=false,degraded=false,protectionFailed=false;
};
using CameraMemoryRead=bool(*)(void*,std::uintptr_t,void*,std::size_t,bool);
using CameraCommit=PatchResult(*)(void*,CameraSiteLifecycle&,bool);
struct CameraReadContext {CameraMemoryRead read;void* context;};
inline bool ReadCameraFloat(std::uintptr_t address,float& value,void* context)noexcept {
    const auto& memory=*static_cast<CameraReadContext*>(context);
    return memory.read(memory.context,address,&value,sizeof(value),false);
}
// Restore known owned operands in a private observation only. The existing
// validators then see the original arithmetic, while every other byte and every
// coefficient is read from live memory. Unknown operands/opcodes are rejected.
inline bool AnalyzeCameraSite(std::size_t index,const CameraSiteLifecycle* installed,
                              CameraMemoryRead read,void* context,
                              CameraOperandPlan& plan,CameraPath& path)noexcept {
    if(index>=cameraRoutines.size()||!read)return false;
    const auto& routine=cameraRoutines[index];
    const auto target=routine.verticalOperand-2;
    std::array<unsigned char,4096> code{};
    const auto bytes=target-routine.entry+512;
    if(target<routine.entry||bytes>code.size()-16||
       !read(context,routine.entry,code.data(),bytes,true))return false;
    if(installed) {
        if(installed->count>installed->words.size())return false;
        for(std::size_t i=0;i<installed->count;++i) {
            const auto& word=installed->words[i];
            if(word.address<routine.entry+2||word.address-routine.entry>bytes-4)return false;
            const auto offset=word.address-routine.entry;
            std::uint32_t operand=0;std::uint16_t opcode=0;
            std::memcpy(&operand,code.data()+offset,4);
            std::memcpy(&opcode,code.data()+offset-2,2);
            if(operand!=word.after||opcode!=word.opcode)return false;
            std::memcpy(code.data()+offset,&word.before,4);
        }
    }
    CameraReadContext memory{read,context};
    if(!AnalyzeCameraOperands(code.data(),bytes,routine.entry,target,0xB6EC1C,0xB6EC18,
                              ReadCameraFloat,&memory,plan))return false;
    path=ValidateCameraFlow(code.data(),bytes,routine,ReadCameraFloat,&memory,plan)?
        routine.path:CameraPath::ScalarOnly;
    if(installed) {
        if(path!=installed->path||plan.externalScalar!=installed->externalScalar)return false;
        for(std::size_t i=0;i<installed->count;++i) {
            const auto& word=installed->words[i];
            if(word.address==plan.horizontal) {
                if(word.before!=0xB6EC1C||word.opcode!=plan.horizontalOpcode)return false;
            }else if(word.address==routine.verticalOperand) {
                if(word.before!=(plan.externalScalar?0xB6EC1Cu:0xB6EC18u)||
                   word.opcode!=plan.verticalOpcode)return false;
            }else return false;
        }
    }
    return true;
}
inline bool RetireCameraSite(CameraSiteLifecycle& site,CameraCommit commit,void* context)noexcept {
    // Active coverage is revoked even when removal fails. Stable cells stay alive.
    site.active=false;
    PatchResult result;
    if(site.count)result=commit(context,site,true);
    else {result.committed=true;result.residualOwned=false;}
    site.protectionFailed=site.protectionFailed||!result.protectionRestored;
    site.degraded=site.protectionFailed||!result.CleanlyRestored();
    return !site.degraded;
}
inline bool RevalidateCameraSite(CameraSiteLifecycle& site,CameraMemoryRead read,void* memory,
                                 CameraCommit commit,void* writer)noexcept {
    CameraOperandPlan plan;CameraPath path=CameraPath::ScalarOnly;
    if(AnalyzeCameraSite(site.index,&site,read,memory,plan,path))return true;
    RetireCameraSite(site,commit,writer);
    return false;
}
inline bool RefreshCameraSite(CameraSiteLifecycle& site,const Settings& settings,float x,float y,
                              CameraCommit commit,void* context)noexcept {
    SensitivityTargets target;
    if(!CalculateCameraSensitivity(settings,x,y,site.externalScalar,site.path,target)) {
        RetireCameraSite(site,commit,context);return false;
    }
    site.horizontal.store(static_cast<float>(target.x),std::memory_order_relaxed);
    site.vertical.store(static_cast<float>(target.y),std::memory_order_relaxed);
    return true;
}
} // namespace mif
