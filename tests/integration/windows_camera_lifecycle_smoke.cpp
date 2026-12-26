// Isolated Win32/x86 lab. Calls the production install/update/restore API with
// real Windows memory/thread/protection APIs. The mapped x86 interoperability
// fixtures are not GTA execution, game dispatch, or compatibility certification.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "camera_flow_contract.h"
#include "sensitivity_fix.h"
#include "thread_freeze.h"
#include "windows_camera_fixture.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <limits>
namespace {
using namespace cameraFixture;
bool KnownCase(const char* name){
    for(const auto* test:{"unchanged","operand","opcode","flow","coefficient","target_range","read_failure",
                         "geometry_update","geometry_suspend","handover_busy","handover_unreadable"})
        if(std::strcmp(name,test)==0)return true;
    return false;
}
bool Active(unsigned index){return (mif::CurrentCameraCoverage(index)&mif::CameraAngularNormalized)!=0;}
void HealthyExcept(unsigned except){for(unsigned i=0;i<5;++i)if(i!=except)Check(Active(i),"unaffected routine remains active");}
void Geometry(std::uintptr_t horizontal,std::uintptr_t vertical,bool direct){
    constexpr unsigned changed=2;
    std::array<unsigned char,6> signature{};
    std::memcpy(signature.data(),reinterpret_cast<const void*>(horizontal-2),signature.size());
    // MOV EAX,imm32 now consumes the old D8. OR EAX,imm32 starts at the
    // remaining 0D and consumes the prior DWORD. Both preserve the sibling boundary.
    const auto start=horizontal-6;
    const unsigned char mov=0xB8;
    Lab::Edit(start,&mov,1);
    Check(std::memcmp(signature.data(),reinterpret_cast<const void*>(horizontal-2),signature.size())==0,
          "foreign edit preserves the original six-byte scalar signature");
    std::array<unsigned char,10> foreign{};
    std::memcpy(foreign.data(),reinterpret_cast<const void*>(start),foreign.size());
    if(direct)mif::SuspendDynamicSensitivity();
    else mif::UpdateSensitivity();
    Check(mif::CurrentCameraCoverage(changed)==mif::CameraDegraded,
          "embedded possible cell reference remains degraded");
    Check(std::memcmp(foreign.data(),reinterpret_cast<const void*>(start),foreign.size())==0,
          "retirement preserves the foreign instruction and embedded DWORD");
    Check(Lab::Word(vertical)==0xB6EC18,"independently valid sibling is restored");
    if(direct)Check(mif::CurrentCameraCoverage(0)==mif::CameraSuspended,"healthy routine is suspended");
    else HealthyExcept(changed);
    const unsigned char fld=0xD9;
    Lab::Edit(start,&fld,1);
    mif::SuspendDynamicSensitivity();
}
struct FreezeHolder {
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HANDLE release=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HANDLE worker=nullptr;
    bool ownsFreeze=false;
    static DWORD WINAPI Hold(void* context){
        auto& holder=*static_cast<FreezeHolder*>(context);
        ThreadFreezeLock freeze(0);
        holder.ownsFreeze=freeze.owns_lock();
        if(!SetEvent(holder.ready))return 1;
        return WaitForSingleObject(holder.release,5000)==WAIT_OBJECT_0?0u:1u;
    }
    bool Start(){
        if(!ready||!release)return false;
        worker=CreateThread(nullptr,0,Hold,this,0,nullptr);
        return worker&&WaitForSingleObject(ready,3000)==WAIT_OBJECT_0&&ownsFreeze;
    }
    bool Release(){
        if(!worker)return false;
        if(!SetEvent(release)||WaitForSingleObject(worker,6000)!=WAIT_OBJECT_0)return false;
        DWORD result=1;
        const bool ok=GetExitCodeThread(worker,&result)!=FALSE&&result==0;
        const bool closed=CloseHandle(worker)!=FALSE;
        worker=nullptr;
        return ok&&closed;
    }
    ~FreezeHolder(){
        if(worker&&!Release())ExitProcess(1);
        if(ready)CloseHandle(ready);
        if(release)CloseHandle(release);
    }
};
void AutonomousHandover(bool busy,unsigned changed,std::uintptr_t horizontal,std::uint32_t installed){
    FreezeHolder holder;
    const auto page=reinterpret_cast<void*>(0x510000);
    DWORD previous=0;
    const bool blocked=busy?holder.Start():VirtualProtect(page,4096,PAGE_NOACCESS,&previous)!=FALSE;
    Check(blocked,"hold cooperative freeze or make code inaccessible for initial handover");
    if(!blocked)return;
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Degraded&&
          mif::CurrentCameraCoverage(changed)==mif::CameraDegraded,"initial handover reports degraded ownership");
    mif::UpdateSensitivity();
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Degraded&&!Active(changed),
          "a raw update cannot override the pending native handover");
    if(busy)Check(Lab::Word(horizontal)==installed,"busy first handover preserves pinned operands");
    DWORD ignored=0;
    Check(busy?holder.Release():VirtualProtect(page,4096,previous,&ignored)!=FALSE,
          "release the external transient condition");
    // No camera mutator or proxy call from here. Wait only on read-only state;
    // the acquire load of Suspended follows the callback's operand withdrawal.
    const auto started=GetTickCount64();
    while(mif::CurrentSensitivityState()!=mif::SensitivityState::Suspended&&GetTickCount64()-started<5000)
        Sleep(10);
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,
          "camera-owned maintenance recovers within the deadline without another proxy call");
}
void MeasureUnchangedUpdate(){
    LARGE_INTEGER frequency{};
    const bool clockValid=QueryPerformanceFrequency(&frequency)!=FALSE&&frequency.QuadPart>0;
    Check(clockValid,"native cost measurement QPC frequency");if(!clockValid)return;
    for(unsigned i=0;i<20;++i)mif::UpdateSensitivity();
    std::array<double,1001> samples{};
    for(auto& sample:samples){
        LARGE_INTEGER begin{},end{};
        const bool began=QueryPerformanceCounter(&begin)!=FALSE;
        mif::UpdateSensitivity();
        const bool ended=QueryPerformanceCounter(&end)!=FALSE;
        const bool valid=began&&ended&&end.QuadPart>=begin.QuadPart;
        Check(valid,"native cost measurement monotonic QPC interval");if(!valid)return;
        sample=static_cast<double>(end.QuadPart-begin.QuadPart)*1000000.0/
               static_cast<double>(frequency.QuadPart);
    }
    std::sort(samples.begin(),samples.end());
    std::printf("PASS: native unchanged lifecycle update cost n=1001 warmup=20 median_us=%.3f p95_us=%.3f p99_us=%.3f max_us=%.3f qpc_hz=%lld; private fixtures, no game/physical latency, no threshold\n",
                samples[500],samples[950],samples[990],samples[1000],
                static_cast<long long>(frequency.QuadPart));
}
}
int main(int argc,char** argv){
    static_assert(sizeof(void*)==4,"this laboratory requires a native x86 process");
    if(argc==2&&KnownCase(argv[1]))return BootstrapChild(argv[1]);
    if(argc!=4||std::strcmp(argv[1],"--fixture-child")!=0||!KnownCase(argv[2])){
        std::fputs("known case argument required; child mode requires bootstrap marker\n",stderr);return 2;
    }
    char* nonceEnd=nullptr;
    const auto nonce=static_cast<std::uint64_t>(std::strtoull(argv[3],&nonceEnd,16));
    if(nonceEnd==argv[3]||*nonceEnd!='\0'){std::fputs("invalid fixture nonce\n",stderr);return 2;}
    argv+=1; // The production scenario below keeps its existing case argument.
    Lab lab(nonce);if(!lab.Valid()){std::fputs("FAIL: bootstrapped documented-address private fixture adoption unavailable\n",stderr);return 1;}
    mif::Settings settings;settings.sensitivity=true;
    const bool targetCase=std::strcmp(argv[1],"target_range")==0;
    if(targetCase){settings.linkAxes=false;settings.sensitivityY=2;}
    mif::ConfigureSensitivity(settings);mif::UpdateSensitivity();
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Active,"production API installs all fixture sites");
    std::array<std::uintptr_t,5> horizontal{};
    std::array<std::uint32_t,5> horizontalCells{},verticalCells{};
    for(unsigned i=0;i<5;++i){
        const auto fixture=camera010::Fixture(i);mif::CameraOperandPlan plan;
        const auto read=[](std::uintptr_t address,float& value,void*)noexcept{std::memcpy(&value,reinterpret_cast<void*>(address),4);return true;};
        Check(mif::AnalyzeCameraOperands(fixture.data(),fixture.size(),mif::cameraRoutines[i].entry,
              mif::cameraRoutines[i].verticalOperand-2,0xB6EC1C,0xB6EC18,read,nullptr,plan),"independent layout identifies scalar operands");
        horizontal[i]=plan.horizontal;horizontalCells[i]=Lab::Word(plan.horizontal);
        verticalCells[i]=Lab::Word(mif::cameraRoutines[i].verticalOperand);
        Check(horizontalCells[i]!=0xB6EC1C&&verticalCells[i]!=0xB6EC18&&Active(i),"production installs stable cell redirects with active coverage");
        MEMORY_BASIC_INFORMATION memory{};VirtualQuery(reinterpret_cast<void*>(plan.horizontal),&memory,sizeof(memory));
        Check(memory.Protect==PAGE_EXECUTE_READ,"production transaction restores code protection");
    }
    constexpr unsigned changed=2;
    const auto vertical=mif::cameraRoutines[changed].verticalOperand;
    const bool geometryUpdate=std::strcmp(argv[1],"geometry_update")==0;
    const bool geometrySuspend=std::strcmp(argv[1],"geometry_suspend")==0;
    const bool handoverBusy=std::strcmp(argv[1],"handover_busy")==0;
    const bool handoverUnreadable=std::strcmp(argv[1],"handover_unreadable")==0;
    if(geometryUpdate||geometrySuspend)Geometry(horizontal[changed],vertical,geometrySuspend);
    else if(handoverBusy||handoverUnreadable)
        AutonomousHandover(handoverBusy,changed,horizontal[changed],horizontalCells[changed]);
    else {
        bool inaccessible=false;
        if(std::strcmp(argv[1],"operand")==0){const std::uint32_t foreign=0xB6EC1C;Lab::Edit(vertical,&foreign,4);}
        else if(std::strcmp(argv[1],"opcode")==0){const unsigned char foreign=0xCC;Lab::Edit(horizontal[changed]-2,&foreign,1);}
        else if(std::strcmp(argv[1],"flow")==0){const unsigned char foreign=0x90;Lab::Edit(mif::cameraRoutines[changed].flow,&foreign,1);}
        else if(std::strcmp(argv[1],"coefficient")==0){Lab::StoreFloat(0x858B3C,2);}
        else if(targetCase){const float value=(std::numeric_limits<float>::max)()*.6f;Lab::StoreFloat(0xB6EC1C,value);Lab::StoreFloat(0xB6EC18,value);}
        else if(std::strcmp(argv[1],"read_failure")==0){DWORD previous=0;Check(VirtualProtect(reinterpret_cast<void*>(0x510000),4096,PAGE_NOACCESS,&previous)!=FALSE,"deny access to one site page");inaccessible=true;}
        else if(std::strcmp(argv[1],"unchanged")!=0){std::fputs("unknown case\n",stderr);return 2;}
        // With unchanged references, ownership/math must still be revalidated before
        // the production cache returns. Only target_range changes those references.
        mif::UpdateSensitivity();
        if(std::strcmp(argv[1],"unchanged")==0){
            Check(mif::CurrentSensitivityState()==mif::SensitivityState::Active,"unchanged healthy reference retains activation");
            for(unsigned i=0;i<5;++i)Check(Lab::Word(horizontal[i])==horizontalCells[i]&&Lab::Word(mif::cameraRoutines[i].verticalOperand)==verticalCells[i],"cache cannot feed targets back into operands");
            MeasureUnchangedUpdate();
        }else{
            Check(!Active(changed),"edited/invalid routine loses active coverage before cache");HealthyExcept(changed);
            Check(mif::CurrentSensitivityState()==mif::SensitivityState::Degraded,"healthy and rejected sites report partial coverage");
            if(inaccessible){
                Check(mif::CurrentCameraCoverage(changed)==mif::CameraDegraded,"unreadable residual remains explicitly degraded");
                DWORD previous=0;Check(VirtualProtect(reinterpret_cast<void*>(0x510000),4096,PAGE_EXECUTE_READ,&previous)!=FALSE,"restore page for cleanup retry");
                // Do not mask a stranded local retirement by immediately forcing
                // a full native handover. Only the camera-owned worker may run.
                const auto started=GetTickCount64();
                while(mif::CurrentCameraCoverage(changed)==mif::CameraDegraded&&GetTickCount64()-started<5000)
                    Sleep(10);
                Check(mif::CurrentCameraCoverage(changed)==mif::CameraConflict&&
                      Lab::Word(horizontal[changed])==0xB6EC1C&&Lab::Word(vertical)==0xB6EC18,
                      "readable-again routine releases its stale words without another input poll");
                HealthyExcept(changed);
            }else if(std::strcmp(argv[1],"opcode")==0){
                Check(mif::CurrentCameraCoverage(changed)==mif::CameraDegraded,"unknown opcode with residual cell remains degraded");
                Check(Lab::Word(horizontal[changed])==horizontalCells[changed]&&
                      *reinterpret_cast<unsigned char*>(horizontal[changed]-2)==0xCC,"unknown foreign instruction and cell operand remain untouched");
                float retained=0;std::memcpy(&retained,reinterpret_cast<void*>(horizontalCells[changed]),4);
                Check(retained==.0025f,"residual cell remains alive at its last safe value");
                // The lab removes only its own injected opcode so handover can retry
                // under the original proven instruction geometry.
                const unsigned char original=0xD8;Lab::Edit(horizontal[changed]-2,&original,1);
            }else{
                Check(mif::CurrentCameraCoverage(changed)==mif::CameraConflict,"clean foreign/invalid site is conflict, no false residual");
                Check(Lab::Word(horizontal[changed])==0xB6EC1C,"owned horizontal operand restored");
                Check(Lab::Word(vertical)==(std::strcmp(argv[1],"operand")==0?0xB6EC1Cu:0xB6EC18u),"foreign vertical edit preserved; owned word removed");
            }
        }
        mif::SuspendDynamicSensitivity();
    }
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,"production handover restores healthy/residual words");
    for(unsigned i=0;i<5;++i){
        Check(!Active(i)&&Lab::Word(horizontal[i])==0xB6EC1C,"handover leaves no active owned horizontal word");
        const auto wanted=i==changed&&std::strcmp(argv[1],"operand")==0?0xB6EC1Cu:0xB6EC18u;
        Check(Lab::Word(mif::cameraRoutines[i].verticalOperand)==wanted,"handover preserves foreign words");
    }
    if(failures)return 1;
    std::printf("PASS: native Windows x86 production lifecycle %s; isolated fixtures, no GTA execution\n",argv[1]);
}
