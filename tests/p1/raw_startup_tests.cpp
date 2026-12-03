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
static std::mutex mutex;static std::condition_variable changed;static bool entered=false,allowReady=false,allowExit=false;
static mif::RawStartup gate,terminal;
static DWORD WINAPI worker(LPVOID){std::unique_lock<std::mutex> l(mutex);entered=true;changed.notify_all();changed.wait(l,[]{return allowReady;});l.unlock();gate.PublishReady();l.lock();changed.wait(l,[]{return allowExit;});return 0;}
static DWORD WINAPI blocked(LPVOID){terminal.BlockRetries();return 1;}
int main(){
 fake::threadFailure=true;check(!gate.Start(worker,50),"creation failure");check(!gate.Start(worker,50)&&fake::createThreadCalls==2,"A06: failed startup retries");
 fake::threadFailure=false;check(!gate.Start(worker,0),"timeout does not publish ready");
 {std::unique_lock<std::mutex> l(mutex);changed.wait(l,[]{return entered;});}
 check(gate.State()==mif::InitState::Starting,"one live starting generation");std::atomic<unsigned> ready{0};std::vector<std::thread> callers;
 for(int i=0;i<8;++i)callers.emplace_back([&]{if(gate.Start(worker,5000))++ready;});
 {std::lock_guard<std::mutex> l(mutex);allowReady=true;}changed.notify_all();for(auto& t:callers)t.join();
 check(ready==8&&fake::createThreadCalls==3,"eight callers join once");check(gate.Start(worker,0),"ready path does not restart");
 {std::lock_guard<std::mutex> l(mutex);allowExit=true;}changed.notify_all();fake::JoinWorkers();
 check(gate.State()==mif::InitState::Fallback,"exit after Ready requires coordinated device recovery");fake::threadFailure=true;const auto stoppedCount=fake::createThreadCalls;check(!gate.Start(worker,50)&&fake::liveThreadHandles==0&&fake::createThreadCalls==stoppedCount,"no blind restart after published capture exits");
 fake::threadFailure=false;check(!terminal.Start(blocked,5000),"terminal cleanup blocks");fake::JoinWorkers();const auto before=fake::createThreadCalls;
 check(!terminal.Start(blocked,1)&&fake::createThreadCalls==before&&fake::liveThreadHandles==0,"terminal state cannot grow worker resources");
 std::puts("PASS: raw startup retry, timeout, concurrent callers and terminal fallback");
}
