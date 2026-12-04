#include "raw_startup.h"
#include "logger.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
#include <cstdio>
#include <cstdlib>
namespace mif {void Record(Event,unsigned) noexcept {}}
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
static std::mutex mutex;
static std::condition_variable changed;
static bool entered=false,allowReady=false,allowStop=false,stopping=false,allowExit=false;
static mif::RawStartup gate,terminal,preReady;
static DWORD StopDuringCleanup(mif::RawStartup& startup) {
    startup.BeginStop();
    std::unique_lock<std::mutex> lock(mutex);
    stopping=true;
    changed.notify_all();
    changed.wait(lock,[]{return allowExit;});
    return 0;
}
static DWORD WINAPI worker(LPVOID) {
    std::unique_lock<std::mutex> lock(mutex);
    entered=true;
    changed.notify_all();
    changed.wait(lock,[]{return allowReady;});
    lock.unlock();
    gate.PublishReady();
    lock.lock();
    changed.wait(lock,[]{return allowStop;});
    lock.unlock();
    return StopDuringCleanup(gate);
}
static DWORD WINAPI failedBeforeReady(LPVOID) { return StopDuringCleanup(preReady); }
static DWORD WINAPI blocked(LPVOID){terminal.BlockRetries();return 1;}
int main(){
 fake::threadFailure=true;check(!gate.Start(worker,50),"creation failure");check(!gate.Start(worker,50)&&fake::createThreadCalls==2,"A06: failed startup retries");
 fake::threadFailure=false;check(!gate.Start(worker,0),"timeout does not publish ready");
 {std::unique_lock<std::mutex> l(mutex);changed.wait(l,[]{return entered;});}
 check(gate.State()==mif::InitState::Starting,"one live starting generation");std::atomic<unsigned> ready{0};std::vector<std::thread> callers;
 for(int i=0;i<8;++i)callers.emplace_back([&]{if(gate.Start(worker,5000))++ready;});
 {std::lock_guard<std::mutex> l(mutex);allowReady=true;}changed.notify_all();for(auto& t:callers)t.join();
 check(ready==8&&fake::createThreadCalls==3,"eight callers join once");check(gate.Start(worker,0),"ready path does not restart");
 {std::lock_guard<std::mutex> l(mutex);allowStop=true;}changed.notify_all();
 {std::unique_lock<std::mutex> l(mutex);changed.wait(l,[]{return stopping;});}
 const auto duringCleanup=gate.State();
 const bool joinedStopping=gate.Start(worker,0);
 const auto duringCleanupCount=fake::createThreadCalls;
 {std::lock_guard<std::mutex> l(mutex);allowExit=true;}changed.notify_all();fake::JoinWorkers();
 check(duringCleanup!=mif::InitState::Ready,"stop publishes unavailability before cleanup completes");
 check(!joinedStopping&&duringCleanupCount==3,"concurrent Start cannot join stopping capture");
 check(gate.State()==mif::InitState::Fallback,"exit after Ready requires coordinated device recovery");fake::threadFailure=true;const auto stoppedCount=fake::createThreadCalls;check(!gate.Start(worker,50)&&fake::liveThreadHandles==0&&fake::createThreadCalls==stoppedCount,"no blind restart after published capture exits");
 fake::threadFailure=false;check(!terminal.Start(blocked,5000),"terminal cleanup blocks");fake::JoinWorkers();const auto before=fake::createThreadCalls;
 check(!terminal.Start(blocked,1)&&fake::createThreadCalls==before&&fake::liveThreadHandles==0,"terminal state cannot grow worker resources");
 stopping=false;allowExit=false;
 check(!preReady.Start(failedBeforeReady,5000),"pre-Ready stop wakes the startup waiter");
 {std::unique_lock<std::mutex> l(mutex);changed.wait(l,[]{return stopping;});}
 const auto failedCount=fake::createThreadCalls;
 check(!preReady.Start(failedBeforeReady,0)&&fake::createThreadCalls==failedCount,
       "pre-Ready retry waits for the stopping worker to exit");
 {std::lock_guard<std::mutex> l(mutex);allowExit=true;}changed.notify_all();fake::JoinWorkers();
 check(preReady.State()==mif::InitState::Failed,"clean pre-Ready stop remains retryable");
 fake::threadFailure=true;
 check(!preReady.Start(failedBeforeReady,0)&&fake::createThreadCalls==failedCount+1&&
       fake::liveThreadHandles==0,"pre-Ready failure retries after worker exit");
 std::puts("PASS: raw startup retry, timeout, stop during cleanup and terminal fallback");
}
