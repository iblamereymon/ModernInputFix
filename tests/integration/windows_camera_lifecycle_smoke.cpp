// Isolated Win32/x86 lab. Calls the production install/update/restore API with
// real Windows memory/thread/protection APIs. The mapped x86 interoperability
// fixtures are not GTA execution, game dispatch, or compatibility certification.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "camera_flow_contract.h"
#include "sensitivity_fix.h"
#include "../unit/camera_010_fixtures.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <limits>
namespace {
unsigned failures=0;
void Check(bool ok,const char* text){if(!ok){++failures;std::fprintf(stderr,"FAIL: %s (Windows error %lu)\n",text,GetLastError());}}
struct Lab {
    void* code=nullptr;void* constants=nullptr;void* references=nullptr;
    Lab(){
        code=VirtualAlloc(reinterpret_cast<void*>(0x500000),0x30000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        constants=VirtualAlloc(reinterpret_cast<void*>(0x850000),0x20000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        references=VirtualAlloc(reinterpret_cast<void*>(0xB60000),0x20000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(!code||!constants||!references)return;
        for(unsigned i=0;i<5;++i){
            const auto fixture=camera010::Fixture(i);const auto& routine=mif::cameraRoutines[i];
            const auto bytes=routine.verticalOperand-2-routine.entry+512;
            std::memcpy(reinterpret_cast<void*>(routine.entry),fixture.data(),bytes);
        }
        StoreFloat(0x859024,-3);StoreFloat(0x858B90,4);StoreFloat(0x85A5C4,.0125f);
        StoreFloat(0x8631B0,-2.5f);StoreFloat(0x858B3C,3);StoreFloat(0x858B50,0);
        StoreFloat(0xB6EC1C,.0025f);StoreFloat(0xB6EC18,.0015f);
        DWORD previous=0;
        Check(VirtualProtect(code,0x30000,PAGE_EXECUTE_READ,&previous)!=FALSE,"fixture becomes executable/read-only");
        Check(FlushInstructionCache(GetCurrentProcess(),code,0x30000)!=FALSE,"fixture cache synchronized");
    }
    ~Lab(){if(code)VirtualFree(code,0,MEM_RELEASE);if(constants)VirtualFree(constants,0,MEM_RELEASE);if(references)VirtualFree(references,0,MEM_RELEASE);}
    bool Valid()const{return code&&constants&&references;}
    static void StoreFloat(std::uintptr_t address,float value){std::memcpy(reinterpret_cast<void*>(address),&value,4);}
    static std::uint32_t Word(std::uintptr_t address){std::uint32_t value=0;std::memcpy(&value,reinterpret_cast<void*>(address),4);return value;}
    static void Edit(std::uintptr_t address,const void* value,std::size_t bytes){
        DWORD previous=0;Check(VirtualProtect(reinterpret_cast<void*>(address),bytes,PAGE_EXECUTE_READWRITE,&previous)!=FALSE,"foreign edit writable");
        std::memcpy(reinterpret_cast<void*>(address),value,bytes);DWORD ignored=0;
        Check(VirtualProtect(reinterpret_cast<void*>(address),bytes,previous,&ignored)!=FALSE,"foreign edit protection restored");
        Check(FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(address),bytes)!=FALSE,"foreign edit cache synchronized");
    }
};
bool Active(unsigned index){return (mif::CurrentCameraCoverage(index)&mif::CameraAngularNormalized)!=0;}
void HealthyExcept(unsigned except){for(unsigned i=0;i<5;++i)if(i!=except)Check(Active(i),"unaffected routine remains active");}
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
    if(argc!=2){std::fputs("case argument required\n",stderr);return 2;}
    Lab lab;if(!lab.Valid()){std::fputs("FAIL: documented-address private fixture allocation unavailable\n",stderr);return 1;}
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
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,"production handover restores healthy/residual words");
    for(unsigned i=0;i<5;++i){
        Check(!Active(i)&&Lab::Word(horizontal[i])==0xB6EC1C,"handover leaves no active owned horizontal word");
        const auto wanted=i==changed&&std::strcmp(argv[1],"operand")==0?0xB6EC1Cu:0xB6EC18u;
        Check(Lab::Word(mif::cameraRoutines[i].verticalOperand)==wanted,"handover preserves foreign words");
    }
    if(failures)return 1;
    std::printf("PASS: native Windows x86 production lifecycle %s; isolated fixtures, no GTA execution\n",argv[1]);
}
