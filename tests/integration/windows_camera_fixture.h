#pragma once
#include <windows.h>
#include "camera_flow_contract.h"
#include "../unit/camera_010_fixtures.h"
#include <cstdio>
#include <cwchar>

namespace cameraFixture {
inline unsigned failures=0;
inline void Check(bool ok,const char* text){if(!ok){++failures;std::fprintf(stderr,"FAIL: %s (Windows error %lu)\n",text,GetLastError());}}
struct FixtureRegion {
    const char* name;
    std::uintptr_t address;
    SIZE_T bytes;
};
constexpr std::array<FixtureRegion,3> fixtureRegions{{
    {"code",0x500000,0x30000},
    {"constants",0x850000,0x20000},
    {"references",0xB60000,0x20000}
}};
struct FixtureMagic {
    std::uint64_t signature=0;
    std::uint32_t address=0,bytes=0,childPid=0;
    std::uint64_t nonce=0;
};
constexpr std::uint64_t fixtureSignature=0x4D494643414D3031ULL;
inline void DescribeMapping(HANDLE process,const FixtureRegion& region,const char* phase){
    MEMORY_BASIC_INFORMATION memory{};
    const SIZE_T queried=VirtualQueryEx(process,reinterpret_cast<void*>(region.address),&memory,sizeof(memory));
    const DWORD error=queried?ERROR_SUCCESS:GetLastError();
    std::fprintf(stderr,
        "INFO: fixture mapping phase=%s region=%s requested=%p bytes=%lu query_bytes=%lu error=%lu base=%p allocation_base=%p region_bytes=%lu state=0x%lx protection=0x%lx allocation_protection=0x%lx type=0x%lx; mapping owner unresolved\n",
        phase,region.name,reinterpret_cast<void*>(region.address),static_cast<unsigned long>(region.bytes),
        static_cast<unsigned long>(queried),error,memory.BaseAddress,memory.AllocationBase,
        static_cast<unsigned long>(memory.RegionSize),memory.State,memory.Protect,memory.AllocationProtect,memory.Type);
}
inline bool ProbeParentLayout(){
    // Diagnose the ordinary initialized process first. A MEM_PRIVATE collision
    // alone does not prove whether the owner is a heap, stack or another mapping.
    std::array<void*,3> allocations{};
    for(std::size_t i=0;i<fixtureRegions.size();++i){
        const auto& region=fixtureRegions[i];
        allocations[i]=VirtualAlloc(reinterpret_cast<void*>(region.address),region.bytes,
                                     MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        const DWORD error=allocations[i]?ERROR_SUCCESS:GetLastError();
        std::fprintf(stderr,"INFO: parent allocation probe region=%s requested=%p bytes=%lu result=%p error=%lu\n",
                     region.name,reinterpret_cast<void*>(region.address),static_cast<unsigned long>(region.bytes),allocations[i],error);
        DescribeMapping(GetCurrentProcess(),region,"parent-before-cleanup");
    }
    bool cleaned=true;
    for(auto* allocation:allocations)if(allocation&&!VirtualFree(allocation,0,MEM_RELEASE)){
        Check(false,"parent diagnostic allocation cleanup");cleaned=false;
    }
    return cleaned;
}
inline void* AdoptRegion(const FixtureRegion& region,std::uint64_t nonce){
    MEMORY_BASIC_INFORMATION memory{};
    const auto requested=reinterpret_cast<void*>(region.address);
    FixtureMagic magic{};SIZE_T copied=0;
    const bool mapped=VirtualQuery(requested,&memory,sizeof(memory))!=0&&
        memory.BaseAddress==requested&&memory.AllocationBase==requested&&memory.RegionSize==region.bytes&&
        memory.State==MEM_COMMIT&&memory.Type==MEM_PRIVATE&&memory.Protect==PAGE_READWRITE;
    const bool owned=mapped&&ReadProcessMemory(GetCurrentProcess(),requested,&magic,sizeof(magic),&copied)!=FALSE&&
        copied==sizeof(magic)&&magic.signature==fixtureSignature&&magic.address==region.address&&
        magic.bytes==region.bytes&&magic.childPid==GetCurrentProcessId()&&magic.nonce==nonce;
    DescribeMapping(GetCurrentProcess(),region,owned?"child-owned":"child-adoption-failed");
    if(!owned){
        std::fprintf(stderr,"FAIL: fixture child cannot adopt region=%s mapped=%u signature_match=%u nonce_match=%u pid_match=%u\n",
                     region.name,mapped?1u:0u,magic.signature==fixtureSignature?1u:0u,
                     magic.nonce==nonce?1u:0u,magic.childPid==GetCurrentProcessId()?1u:0u);
        return nullptr;
    }
    return requested;
}
struct ChildProcess {
    PROCESS_INFORMATION info{};
    bool finished=false;
    bool CloseHandles(){
        bool closed=true;
        if(info.hThread&&!CloseHandle(info.hThread)){Check(false,"close fixture child thread handle");closed=false;}
        if(info.hProcess&&!CloseHandle(info.hProcess)){Check(false,"close fixture child process handle");closed=false;}
        info.hThread=nullptr;info.hProcess=nullptr;
        return closed;
    }
    ~ChildProcess(){
        if(info.hProcess&&!finished){
            if(!TerminateProcess(info.hProcess,1))Check(false,"terminate failed fixture bootstrap child");
            if(WaitForSingleObject(info.hProcess,5000)!=WAIT_OBJECT_0)Check(false,"wait for terminated fixture bootstrap child");
        }
        CloseHandles();
    }
};
inline int BootstrapChild(const char* caseName){
    if(!ProbeParentLayout())return 1;
    std::array<wchar_t,32768> image{},command{};
    const DWORD imageLength=GetModuleFileNameW(nullptr,image.data(),static_cast<DWORD>(image.size()));
    if(!imageLength||imageLength>=image.size()){Check(false,"resolve native fixture executable path");return 1;}
    LARGE_INTEGER tick{};QueryPerformanceCounter(&tick);
    const std::uint64_t nonce=static_cast<std::uint64_t>(tick.QuadPart)^GetTickCount64()^
                              (static_cast<std::uint64_t>(GetCurrentProcessId())<<32);
    if(swprintf_s(command.data(),command.size(),L"\"%ls\" --fixture-child %hs %llx",image.data(),
                  caseName,static_cast<unsigned long long>(nonce))<0){
        Check(false,"format native fixture child command");return 1;
    }
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    startup.dwFlags=STARTF_USESTDHANDLES;startup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput=GetStdHandle(STD_OUTPUT_HANDLE);startup.hStdError=GetStdHandle(STD_ERROR_HANDLE);
    ChildProcess child;
    if(!CreateProcessW(image.data(),command.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED,nullptr,nullptr,&startup,&child.info)){
        Check(false,"create suspended native fixture child");return 1;
    }
    for(const auto& region:fixtureRegions){
        const auto requested=reinterpret_cast<void*>(region.address);
        void* allocation=VirtualAllocEx(child.info.hProcess,requested,region.bytes,
                                        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        const DWORD error=allocation?ERROR_SUCCESS:GetLastError();
        std::fprintf(stderr,"INFO: suspended child allocation region=%s requested=%p bytes=%lu result=%p error=%lu pid=%lu\n",
                     region.name,requested,static_cast<unsigned long>(region.bytes),allocation,error,child.info.dwProcessId);
        DescribeMapping(child.info.hProcess,region,"suspended-child-before-resume");
        if(allocation!=requested){
            std::fprintf(stderr,"FAIL: suspended fixture allocation region=%s Windows error=%lu\n",region.name,error);return 1;
        }
        FixtureMagic magic{};magic.signature=fixtureSignature;
        magic.address=static_cast<std::uint32_t>(region.address);magic.bytes=static_cast<std::uint32_t>(region.bytes);
        magic.childPid=child.info.dwProcessId;magic.nonce=nonce;
        SIZE_T written=0;
        if(!WriteProcessMemory(child.info.hProcess,allocation,&magic,sizeof(magic),&written)||written!=sizeof(magic)){
            Check(false,"write fixture ownership marker into suspended child");return 1;
        }
    }
    if(ResumeThread(child.info.hThread)==static_cast<DWORD>(-1)){
        Check(false,"resume prepared native fixture child");return 1;
    }
    const DWORD wait=WaitForSingleObject(child.info.hProcess,60000);
    if(wait!=WAIT_OBJECT_0){
        const DWORD error=wait==WAIT_FAILED?GetLastError():ERROR_TIMEOUT;
        std::fprintf(stderr,"FAIL: native fixture child wait result=%lu error=%lu; terminating child\n",wait,error);return 1;
    }
    child.finished=true;DWORD exitCode=1;
    if(!GetExitCodeProcess(child.info.hProcess,&exitCode)){Check(false,"read native fixture child exit code");return 1;}
    if(exitCode)std::fprintf(stderr,"FAIL: native fixture child case=%s pid=%lu exit_code=0x%lx\n",caseName,child.info.dwProcessId,exitCode);
    if(!child.CloseHandles())return 1;
    return static_cast<int>(exitCode);
}
struct Lab {
    void* code=nullptr;void* constants=nullptr;void* references=nullptr;
    explicit Lab(std::uint64_t nonce){
        // Only the suspended-process bootstrap may create these mappings. The
        // running child adopts exact private regions carrying its PID and nonce.
        code=AdoptRegion(fixtureRegions[0],nonce);
        constants=AdoptRegion(fixtureRegions[1],nonce);
        references=AdoptRegion(fixtureRegions[2],nonce);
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
} // namespace cameraFixture
