#pragma once
#include "camera_flow_contract.h"
#include "patch_transaction.h"
#include <atomic>
namespace mif {
struct CameraDependencies {
    struct Value {std::uintptr_t address=0;std::uint32_t bits=0;};
    // Current contracts use at most four unique constants. A future contract
    // exceeding this fixed budget remains correct through full validation.
    std::array<Value,16> values{};
    std::size_t count=0;
    bool complete=true;
    void Observe(std::uintptr_t address,float value)noexcept {
        std::uint32_t bits=0;std::memcpy(&bits,&value,sizeof(bits));
        for(std::size_t i=0;i<count;++i)if(values[i].address==address){
            if(values[i].bits!=bits)complete=false;
            return;
        }
        if(count==values.size()){complete=false;return;}
        values[count++]={address,bits};
    }
};
struct CameraValidationCache {
    std::array<unsigned char,4096> code{};
    CameraDependencies dependencies{};
    CameraOperandPlan plan{};
    CameraPath path=CameraPath::ScalarOnly;
    std::size_t index=0,bytes=0;
    bool valid=false;
};
// Process-lifetime cells. Retirement never destroys cells that foreign code may
// have observed, including transactions whose cleanup could not be certified.
struct CameraSiteLifecycle {
    std::array<PatchWord,2> words{};
    std::size_t count=0,index=0;
    alignas(4) std::atomic<float> horizontal{0},vertical{0};
    CameraPath path=CameraPath::ScalarOnly;
    bool externalScalar=false,active=false,degraded=false,protectionFailed=false,retryable=false;
    unsigned rollbackUncertain=0;
    CameraValidationCache validation{};
};
using CameraMemoryRead=bool(*)(void*,std::uintptr_t,void*,std::size_t,bool);
using CameraCommit=PatchResult(*)(void*,CameraSiteLifecycle&,bool);
struct CameraReadContext {
    CameraMemoryRead read;
    void* context;
    CameraDependencies* dependencies=nullptr;
};
inline bool ReadCameraFloat(std::uintptr_t address,float& value,void* context)noexcept {
    const auto& memory=*static_cast<CameraReadContext*>(context);
    if(!memory.read(memory.context,address,&value,sizeof(value),false)){
        if(memory.dependencies)memory.dependencies->complete=false;
        return false;
    }
    if(memory.dependencies)memory.dependencies->Observe(address,value);
    return true;
}
inline bool SameCameraDependencies(const CameraDependencies& dependencies,CameraMemoryRead read,
                                   void* context,bool& readFailed)noexcept {
    for(std::size_t i=0;i<dependencies.count;++i){
        const auto& expected=dependencies.values[i];std::uint32_t bits=0;
        if(!read(context,expected.address,&bits,sizeof(bits),false)){
            readFailed=true;return false;
        }
        if(bits!=expected.bits)return false;
    }
    return true;
}
// Restore known owned operands in a private observation only. The existing
// validators then see the original arithmetic, while every other byte and every
// coefficient is read from live memory. Unknown operands/opcodes are rejected.
inline bool AnalyzeCameraSite(std::size_t index,const CameraSiteLifecycle* installed,
                              CameraMemoryRead read,void* context,
                              CameraOperandPlan& plan,CameraPath& path,
                              CameraValidationCache* certificate=nullptr)noexcept {
    const bool previouslyCertified=certificate&&certificate->valid;
    if(certificate)certificate->valid=false;
    if(index>=cameraRoutines.size()||!read)return false;
    const auto& routine=cameraRoutines[index];
    const auto target=routine.verticalOperand-2;
    // A successful read initializes exactly bytes; all consumers are bounded
    // by that extent, so there is no need to clear the unused stack tail.
    std::array<unsigned char,4096> code;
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
    bool readFailed=false,reused=false,arithmeticValidated=false;
    CameraDependencies dependencies;
    // Exact bytes and every observed constant are fresh on every call. Reuse
    // only avoids HDE/flow decoding; it never caches a process memory read.
    if(previouslyCertified&&certificate->index==index&&certificate->bytes==bytes&&
       std::memcmp(certificate->code.data(),code.data(),bytes)==0&&
       SameCameraDependencies(certificate->dependencies,read,context,readFailed)){
        plan=certificate->plan;path=certificate->path;reused=true;
    }else{
        dependencies.complete=!readFailed;
        CameraReadContext memory{read,context,&dependencies};
        if(!AnalyzeCameraOperands(code.data(),bytes,routine.entry,target,0xB6EC1C,0xB6EC18,
                                  ReadCameraFloat,&memory,plan))return false;
        arithmeticValidated=ValidateCameraFlow(code.data(),bytes,routine,ReadCameraFloat,&memory,plan);
        path=arithmeticValidated?routine.path:CameraPath::ScalarOnly;
    }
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
    if(certificate){
        if(reused)certificate->valid=true;
        else if(arithmeticValidated&&dependencies.complete){
            std::memcpy(certificate->code.data(),code.data(),bytes);
            certificate->bytes=bytes;certificate->index=index;
            certificate->dependencies=dependencies;
            certificate->plan=plan;certificate->path=path;certificate->valid=true;
        }
        // Scalar-only fallback and incomplete/failed observations are never
        // certificates, even when the scalar operand plan itself is usable.
    }
    return true;
}
inline void RememberCameraRollback(CameraSiteLifecycle& site,const PatchResult& result)noexcept {
    site.protectionFailed=site.protectionFailed||!result.protectionRestored;
    if(!site.protectionFailed&&result.flushVerified)
        site.rollbackUncertain&=~result.originalWords;
    site.rollbackUncertain|=result.rollbackUncertain;
    site.degraded=site.protectionFailed||site.rollbackUncertain!=0||!result.CleanlyRestored();
}
inline bool RetireCameraSite(CameraSiteLifecycle& site,CameraCommit commit,void* context)noexcept {
    // Active coverage is revoked even when removal fails. Stable cells stay alive.
    site.active=false;site.validation.valid=false;
    PatchResult result;
    if(site.count)result=commit(context,site,true);
    else {result.committed=true;result.residualOwned=false;}
    RememberCameraRollback(site,result);
    return !site.degraded;
}
inline bool RevalidateCameraSite(CameraSiteLifecycle& site,CameraMemoryRead read,void* memory,
                                 CameraCommit commit,void* writer)noexcept {
    CameraOperandPlan plan;CameraPath path=CameraPath::ScalarOnly;
    if(AnalyzeCameraSite(site.index,&site,read,memory,plan,path,&site.validation))return true;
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
