// Actual input implementation plus real host threads; Win32 locks use mutex doubles.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <thread>
#include <vector>
#ifndef MIF_RAW_SOURCE_PATH
#define MIF_RAW_SOURCE_PATH "../../src/raw_input.cpp"
#endif
#include MIF_RAW_SOURCE_PATH
namespace inputclock { void Initialize() {} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return 0;} }
namespace legacy { HWND TargetWindow(){return nullptr;} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){} }
static void require(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
static void emit(){RAWMOUSE m{};m.lLastX=1;m.lLastY=1;rawmouse::AccumulateMouse(m);}
namespace {
std::atomic<bool> entered{false},allowCommit{false},firstLock{true};
SRWLOCK* watched=nullptr;
void HoldProducer(SRWLOCK* lock) {
 if(lock==watched&&firstLock.exchange(false)){
  entered=true;while(!allowCommit.load())std::this_thread::yield();
 }
}
}
int main(){
 rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::g_lastForegroundCheckTicks=1;
#ifndef MIF_REPORT_COUNT
#define MIF_REPORT_COUNT 40000
#endif
 constexpr unsigned reports=MIF_REPORT_COUNT,consumers=4;
 int slots[consumers];for(auto& slot:slots)slot=rawmouse::AcquireSlot();
 std::atomic<bool> start{false},done{false};
 std::atomic<unsigned> inconsistencies{0};
 LONGLONG totalsX[consumers]{},totalsY[consumers]{};
 std::vector<std::thread> readers;
 for(unsigned c=0;c<consumers;++c)readers.emplace_back([&,c]{
  while(!start.load())std::this_thread::yield();
  do {MouseSample s{};rawmouse::Take(slots[c],&s);if(s.x!=s.y)++inconsistencies;totalsX[c]+=s.x;totalsY[c]+=s.y;}while(!done.load());
  MouseSample s{};rawmouse::Take(slots[c],&s);if(s.x!=s.y)++inconsistencies;totalsX[c]+=s.x;totalsY[c]+=s.y;
 });
 std::thread producer([&]{while(!start.load())std::this_thread::yield();for(unsigned i=0;i<reports;++i)emit();done=true;});
 start=true;producer.join();for(auto& reader:readers)reader.join();
 require(inconsistencies==0,"A01: every concurrent diagonal snapshot remains coherent");
 for(unsigned c=0;c<consumers;++c)require(totalsX[c]==reports&&totalsY[c]==reports,"concurrent consumers retain all movement exactly once");
 for(int slot:slots)rawmouse::ReleaseSlot(slot);
 int slot=rawmouse::AcquireSlot();watched=&rawmouse::g_accumulators[slot].lock;
 fake::afterSrwLock=&HoldProducer;
 std::thread inFlight(emit);
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(!entered.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
 require(entered,"producer reached in-flight report");
 std::atomic<bool> releaseStarted{false};
 auto reclaimer=std::async(std::launch::async,[&]{releaseStarted=true;rawmouse::ReleaseSlot(slot);return rawmouse::AcquireSlot();});
 while(!releaseStarted.load())std::this_thread::yield();
 require(reclaimer.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout,"slot cannot be reclaimed while a report still owns it");
 allowCommit=true;inFlight.join();
 require(reclaimer.get()==slot,"slot reuse after completed producer");
 fake::afterSrwLock=nullptr;
 MouseSample sample{};rawmouse::Take(slot,&sample);
 require(sample.x==0&&sample.y==0&&sample.buttons==0,"A03: old generation cannot contaminate reused slot");
 rawmouse::ReleaseSlot(slot);
 std::printf("PASS: %u diagonal reports, four concurrent consumers, controlled in-flight slot reuse\n",reports);
}
