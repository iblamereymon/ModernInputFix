// Actual Windows SDK/kernel. NEVER put tests/support on this include path.
#include "raw_startup.h"
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
namespace {
mif::RawStartup startup;
HANDLE readyAllowed=nullptr,exitAllowed=nullptr;
std::atomic<bool> normalPriority{false};
DWORD WINAPI Worker(LPVOID) {
    normalPriority.store(GetThreadPriority(GetCurrentThread())==THREAD_PRIORITY_NORMAL);
    if(WaitForSingleObject(readyAllowed,5000)!=WAIT_OBJECT_0) return 1;
    startup.PublishReady();
    return WaitForSingleObject(exitAllowed,5000)==WAIT_OBJECT_0?0u:1u;
}
}
int main() {
    readyAllowed=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    exitAllowed=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!readyAllowed || !exitAllowed) return 1;
    if(startup.Start(&Worker,0) || startup.State()!=mif::InitState::Starting) return 1;
    std::atomic<unsigned> joined{0};std::vector<std::thread> callers;
    for(unsigned i=0;i<8;++i) callers.emplace_back([&]{if(startup.Start(&Worker))++joined;});
    const bool released=SetEvent(readyAllowed)!=FALSE;
    for(auto& caller:callers) caller.join();
    if(!released || joined.load()!=8 || !normalPriority.load() || startup.State()!=mif::InitState::Ready) return 1;
    if(!SetEvent(exitAllowed)) return 1;
    const ULONGLONG begin=GetTickCount64();
    while(startup.State()==mif::InitState::Ready && GetTickCount64()-begin<5000) Sleep(1);
    if(startup.State()!=mif::InitState::Fallback) return 1;
    if(!CloseHandle(readyAllowed) || !CloseHandle(exitAllowed)) return 1;
    std::puts("PASS: actual Windows SRW/CV, CRT worker, bounded join, eight callers and normal priority");
}
