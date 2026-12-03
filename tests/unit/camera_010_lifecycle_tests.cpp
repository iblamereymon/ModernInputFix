#include "camera_site_lifecycle.h"
#include "camera_010_fixtures.h"
#include <cstdio>
#include <cstring>
#include <limits>
namespace {
unsigned decoderCalls=0;
}
// Only this test executable wraps HDE. The unchanged vendor C object is built
// with its exported symbol renamed; production has no instrumentation branch.
extern "C" unsigned int mif_camera_010_original_hde32_disasm(const void*,hde32s*);
extern "C" unsigned int hde32_disasm(const void* code,hde32s* decoded){
    ++decoderCalls;return mif_camera_010_original_hde32_disasm(code,decoded);
}
namespace {
unsigned failures=0;
void Check(bool condition,const char* text){if(!condition){++failures;std::fprintf(stderr,"FAIL: %s\n",text);}}
struct Memory {
    std::array<std::array<unsigned char,4096>,5> code{};
    float minus3=-3,plus4=4,fov=.0125f,minus25=-2.5f,plus3=3,zero=0;
    int writes=0,prepares=0,restores=0,flushes=0;
    int failWrite=-1,failWriteAgain=-1,failPrepare=-1,failRestore=-1,failFlush=-1;
    unsigned codeReads=0,coefficientReads=0;
    bool unreadable=false,coefficientUnreadable=false;
    Memory(){for(unsigned i=0;i<5;++i)code[i]=camera010::Fixture(i);}
    unsigned char* Find(std::uintptr_t address,std::size_t bytes){
        for(unsigned i=0;i<5;++i){const auto base=mif::cameraRoutines[i].entry;
            const auto extent=mif::cameraRoutines[i].verticalOperand-2-base+512;
            if(address>=base&&address-base<=extent&&bytes<=extent-(address-base))return code[i].data()+address-base;}
        return nullptr;
    }
    std::uint32_t Word(std::uintptr_t address){std::uint32_t value=0;std::memcpy(&value,Find(address,4),4);return value;}
    void Word(std::uintptr_t address,std::uint32_t value){std::memcpy(Find(address,4),&value,4);}
};
bool Read(void* p,std::uintptr_t address,void* output,std::size_t bytes,bool executable) {
    auto& m=*static_cast<Memory*>(p);if(m.unreadable)return false;
    if(executable&&bytes>6)++m.codeReads;
    if(const auto* source=m.Find(address,bytes)){std::memcpy(output,source,bytes);return true;}
    ++m.coefficientReads;if(m.coefficientUnreadable)return false;
    const float* value=nullptr;
    switch(address){case 0x859024:value=&m.minus3;break;case 0x858B90:value=&m.plus4;break;
    case 0x85A5C4:value=&m.fov;break;case 0x8631B0:value=&m.minus25;break;
    case 0x858B3C:value=&m.plus3;break;case 0x858B50:value=&m.zero;break;default:return false;}
    if(bytes!=4)return false;
    std::memcpy(output,value,4);return true;
}
bool ReadWord(void* p,const mif::PatchWord& word,std::uint32_t& value,std::uint16_t& opcode){
    return Read(p,word.address,&value,4,true)&&Read(p,word.address-2,&opcode,2,true);
}
bool Protect(void* p,std::uintptr_t,bool enable,std::uint32_t& protection){
    auto& m=*static_cast<Memory*>(p);
    if(enable){protection=0x20;return m.prepares++!=m.failPrepare;}
    return m.restores++!=m.failRestore;
}
bool Write(void* p,std::uintptr_t address,std::uint32_t value){
    auto& m=*static_cast<Memory*>(p);const int call=m.writes++;
    if(call==m.failWriteAgain)return false; // Rollback failure before any store.
    m.Word(address,value);return call!=m.failWrite;
}
bool Flush(void* p){auto& m=*static_cast<Memory*>(p);return m.flushes++!=m.failFlush;}
mif::PatchResult Commit(void* p,mif::CameraSiteLifecycle& site,bool restore){
    return mif::CommitPatchWords(site.words.data(),site.count,restore,{p,ReadWord,Protect,Write,Flush});
}
void Prepare(Memory& memory,mif::CameraSiteLifecycle& site,unsigned index){
    site.index=index;mif::CameraOperandPlan plan;
    Check(mif::AnalyzeCameraSite(index,nullptr,Read,&memory,plan,site.path),"fixture is a production-accepted scalar layout");
    Check(site.path==mif::cameraRoutines[index].path,"fixture certifies ordered angular flow");
    site.externalScalar=plan.externalScalar;site.count=2;
    // Synthetic unique 32-bit destinations; portable tests never dereference them.
    site.words[0]={plan.horizontal,0xB6EC1C,0x100000u+index*8,plan.horizontalOpcode};
    site.words[1]={mif::cameraRoutines[index].verticalOperand,0xB6EC18,0x100004u+index*8,plan.verticalOpcode};
}
void Install(Memory& memory,mif::CameraSiteLifecycle& site,unsigned index){
    Prepare(memory,site,index);
    Check(Commit(&memory,site,false).Complete(),"real transaction installs both scalar operands");site.active=true;
}
void Ownership(){
    for(unsigned changed=0;changed<5;++changed)for(unsigned kind=0;kind<4;++kind){
        Memory memory;std::array<mif::CameraSiteLifecycle,5> sites{};
        for(unsigned i=0;i<5;++i)Install(memory,sites[i],i);
        for(auto& site:sites)Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"installed canonicalization accepts only owned operands");
        auto& site=sites[changed];const auto h=site.words[0].address,v=site.words[1].address;
        if(kind==0)memory.Word(v,0x12345678);
        if(kind==1)*memory.Find(h-2,1)=0xD9; // fmul -> fld, operand remains owned (FollowPed has fld already).
        if(kind==1&&changed==1)*memory.Find(h-2,1)=0xD8;
        if(kind==2)*memory.Find(mif::cameraRoutines[changed].flow,1)=0x90;
        if(kind==3){if(changed==1||changed==4)memory.minus25=-2;else memory.minus3=-2;}
        Check(!mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"foreign operand/opcode/flow/coefficient revokes installed contract");
        Check(!site.active&&site.degraded==(kind==1),"unknown opcode retains residual; clean conflicts leave no false active state");
        Check(memory.Word(h)==(kind==1?site.words[0].after:site.words[0].before),"unknown opcode preserves bytes; known owned horizontal word restored");
        Check(memory.Word(v)==(kind==0?0x12345678u:site.words[1].before),"foreign operand preserved, owned vertical word restored");
        if(kind==1)Check(*memory.Find(h-2,1)==(changed==1?0xD8:0xD9),"foreign opcode preserved");
        for(unsigned i=0;i<5;++i)if(i!=changed)Check(sites[i].active&&memory.Word(sites[i].words[0].address)==sites[i].words[0].after,"unaffected site stays installed");
    }
}
void Targets(){
    Memory memory;std::array<mif::CameraSiteLifecycle,5> sites{};mif::Settings settings;
    settings.linkAxes=false;settings.sensitivityX=1;settings.sensitivityY=2;
    for(unsigned i=0;i<5;++i)Install(memory,sites[i],i);
    const float source=(std::numeric_limits<float>::max)()*.6f;
    for(auto& site:sites)mif::RefreshCameraSite(site,settings,source,source,Commit,&memory);
    // Y multipliers: first/rocket=1.5, follow/aim=1.25, M16=2.
    for(unsigned i=0;i<5;++i){
        Check(sites[i].active==(i!=2),"overflow retires M16 only, normalized routines remain usable");
        Check(memory.Word(sites[i].words[0].address)==(i==2?sites[i].words[0].before:sites[i].words[0].after),"target failure restoration is local");
    }
    for(auto& site:sites)if(site.active)Check(mif::RefreshCameraSite(site,settings,0,0,Commit,&memory)&&site.horizontal.load()==0,"zero target remains valid");
}
void Faults(){
    for(unsigned fault=0;fault<5;++fault){
        Memory memory;mif::CameraSiteLifecycle site;Prepare(memory,site,0);
        if(fault==0)memory.failPrepare=0;
        if(fault==1)memory.failWrite=1;
        if(fault==2)memory.failFlush=0;
        if(fault==3)memory.failRestore=0;
        if(fault==4){memory.failWrite=1;memory.failWriteAgain=2;}
        const auto result=Commit(&memory,site,false);
        Check(!result.Complete(),"installation failure cannot be active");
        Check(result.residualOwned==(fault>=3),"post-failure ownership inspection distinguishes rollback from residual install");
        Check(result.rollbackComplete==(fault!=4),"failed rollback is reported independently of ownership");
        Check(result.protectionRestored==(fault!=3),"failed protection restoration is explicit");
    }
    for(unsigned fault=0;fault<6;++fault){Memory memory;mif::CameraSiteLifecycle site;Install(memory,site,0);
        if(fault==0)memory.failPrepare=memory.prepares;
        if(fault==1)memory.failWrite=memory.writes+1;
        if(fault==2)memory.failFlush=memory.flushes;
        if(fault==3)memory.failRestore=memory.restores;
        if(fault==4)memory.unreadable=true;
        if(fault==5){memory.failWrite=memory.writes+1;memory.failWriteAgain=memory.writes+2;}
        Check(!mif::RetireCameraSite(site,Commit,&memory)&&!site.active&&site.degraded,"failed retirement never reports active or clean coverage");
        if(fault<3)Check(memory.Word(site.words[0].address)==site.words[0].after,"failed retirement rollback preserves stable owned cells");
        memory.failPrepare=memory.failWrite=memory.failWriteAgain=memory.failFlush=memory.failRestore=-1;memory.unreadable=false;
        const bool clean=mif::RetireCameraSite(site,Commit,&memory);
        Check(clean==(fault!=3),"retry clears ownership; failed protection restoration remains conservatively degraded");
    }
}
void RepeatedValidation(){
    constexpr unsigned dependencies[]{3,3,4,3,3};
    for(unsigned index=0;index<5;++index){
        Memory memory;mif::CameraSiteLifecycle site;Install(memory,site,index);
        Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"first installed observation fully validates the contract");
        const auto decoded=decoderCalls,codeReads=memory.codeReads,coefficientReads=memory.coefficientReads;
        const int writes=memory.writes;
        for(unsigned repeat=0;repeat<64;++repeat)
            Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"unchanged installed site remains certified");
        Check(decoderCalls==decoded,"unchanged exact code and fresh dependencies avoid all repeated HDE decoding");
        Check(memory.codeReads-codeReads==64,"each cached certification still reads the entire live code observation");
        Check(memory.coefficientReads-coefficientReads==64*dependencies[index],"each cached certification freshly reads every coefficient dependency");
        Check(memory.writes==writes&&site.active,"certification reuse never rewrites code or changes site activation");
        *memory.Find(mif::cameraRoutines[index].entry,1)=0x91; // Equivalent one-byte instruction boundary outside the certified mouse flow.
        Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory)&&decoderCalls>decoded,"any changed observed byte forces full HDE and flow validation");
        const auto refreshed=decoderCalls;
        Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory)&&decoderCalls==refreshed,"accepted same-contract code change refreshes the exact snapshot");
        memory.unreadable=true;
        Check(!mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory)&&!site.active&&site.degraded,"cached certification never hides unreadable live code or residual ownership");
    }
    Memory memory;mif::CameraSiteLifecycle site;Install(memory,site,0);
    Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"dependency failure fixture starts certified");
    memory.coefficientUnreadable=true;
    Check(!mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory)&&!site.active,"cached certification never hides a fresh coefficient read failure");

    Memory scalarMemory;mif::CameraSiteLifecycle scalar;Install(scalarMemory,scalar,0);
    scalar.path=mif::CameraPath::ScalarOnly;scalarMemory.coefficientUnreadable=true;
    for(unsigned repeat=0;repeat<3;++repeat){
        const auto decoded=decoderCalls;
        Check(mif::RevalidateCameraSite(scalar,Read,&scalarMemory,Commit,&scalarMemory)&&decoderCalls>decoded,"incomplete scalar fallback observation is never reusable certification");
    }
}
void DependencyMutations(){
    const std::array<std::array<std::uintptr_t,4>,5> addresses{{
        {{0x859024,0x858B90,0x85A5C4,0}},
        {{0x8631B0,0x858B90,0x85A5C4,0}},
        {{0x858B50,0x859024,0x858B3C,0x85A5C4}},
        {{0x859024,0x858B90,0x85A5C4,0}},
        {{0x85A5C4,0x858B90,0x8631B0,0}}
    }};
    for(unsigned index=0;index<5;++index)for(const auto address:addresses[index]){
        if(!address)continue;
        Memory memory;mif::CameraSiteLifecycle site;Install(memory,site,index);
        Check(mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory),"each dependency mutation starts with an accepted certificate");
        float* coefficient=nullptr;
        switch(address){
        case 0x859024:coefficient=&memory.minus3;break;case 0x858B90:coefficient=&memory.plus4;break;
        case 0x85A5C4:coefficient=&memory.fov;break;case 0x8631B0:coefficient=&memory.minus25;break;
        case 0x858B3C:coefficient=&memory.plus3;break;case 0x858B50:coefficient=&memory.zero;break;
        default:break;
        }
        Check(coefficient!=nullptr,"dependency fixture address is explicitly backed");
        if(!coefficient)continue;
        *coefficient+=1;
        const auto decoded=decoderCalls;
        Check(!mif::RevalidateCameraSite(site,Read,&memory,Commit,&memory)&&decoderCalls>decoded,
              "every captured coefficient change forces full validation and revokes its routine");
        Check(!site.active&&!site.degraded&&!site.validation.valid,
              "clean retirement invalidates its certificate and leaves no false active coverage");
    }
    // Fixed storage must fail closed rather than silently omit a future
    // validator's seventeenth dependency. Addresses here are synthetic keys.
    mif::CameraDependencies dependencies;
    for(std::size_t i=0;i<dependencies.values.size();++i)dependencies.Observe(i,1);
    Check(dependencies.complete,"the full fixed dependency budget is usable");
    dependencies.Observe(dependencies.values.size(),1);
    Check(!dependencies.complete,"dependency overflow makes an observation non-cacheable");
    mif::CameraDependencies changing;changing.Observe(1,1);changing.Observe(1,2);
    Check(!changing.complete,"inconsistent repeated reads cannot certify an observation");
}
} // namespace
int main(){Ownership();Targets();Faults();RepeatedValidation();DependencyMutations();if(failures)return 1;std::puts("PASS: production camera lifecycle core, synthetic memory; no Windows/GTA execution");}
