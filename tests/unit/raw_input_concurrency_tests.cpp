// Actual input implementation plus real host threads; Win32 locks use mutex doubles.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <thread>
#include <vector>
#ifndef MIF_RAW_SOURCE_PATH
#define MIF_RAW_SOURCE_PATH "../../src/raw_input.cpp"
#endif
#include "raw_capture_fixture.h"
#include MIF_RAW_SOURCE_PATH
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
 void Initialize() {} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return 0;} }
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
static void WaitForProducer() {
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(!entered.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
 if (!entered) allowCommit=true; // Let fixture teardown take the watched lock on failure.
 require(entered,"producer reached controlled lock boundary");
}
static void InFlightEpoch(const char* transition,bool pauseEarlierSlot=false) {
 const int earlier=pauseEarlierSlot?mif_test::AcquireConsumer():rawmouse::kInvalidSlot;
 const int slot=mif_test::AcquireConsumer();
 require(slot!=rawmouse::kInvalidSlot,"epoch test slot acquired");
 watched=&rawmouse::g_accumulators[pauseEarlierSlot?earlier:slot].lock;
 entered=false;allowCommit=false;firstLock=true;
 fake::beforeSrwLock=&HoldProducer;
 // Movement, a button edge, and wheel must all remain in the admitted epoch.
 std::thread producer([]{
  RAWMOUSE report{};report.lLastX=17;report.lLastY=-23;
  report.usButtonFlags=RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_WHEEL;
  report.usButtonData=120;rawmouse::AccumulateMouse(report);
 });
 WaitForProducer(); // Report is decoded and has selected the old slot, without owning it.
 if(std::strcmp(transition,"reuse")==0){
  rawmouse::ReleaseSlot(slot);
  require(mif_test::AcquireConsumer()==slot,"replacement uses released slot");
 }else if(std::strcmp(transition,"reenable")==0){
  rawmouse::SetConsumerEnabled(slot,false);rawmouse::SetConsumerEnabled(slot,true);
 }else if(std::strcmp(transition,"same-state")==0)rawmouse::SetConsumerEnabled(slot,true);
 else if(std::strcmp(transition,"focus")==0)rawmouse::FlushFocusEpoch(true);
 else rawmouse::Reset(slot);
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 require(rawmouse::SetNotificationEvent(slot,event),"new epoch notification registered");
 allowCommit=true;producer.join();fake::beforeSrwLock=nullptr;
 rawmouse::SignalNotification();
 MouseSample sample{};
 if(pauseEarlierSlot&&std::strcmp(transition,"focus")!=0){
  rawmouse::Take(earlier,&sample);
  require(sample.x==17&&sample.y==-23&&sample.wheel==120&&sample.buttons==1,
          "unaffected consumer retains old report exactly once");
 }
 rawmouse::Take(slot,&sample);
 require(sample.x==0&&sample.y==0&&sample.wheel==0&&sample.horizontalWheel==0&&sample.buttons==0,
         "pre-lock report cannot contaminate replacement/reacquired/reset epoch");
 require(WaitForSingleObject(event,0)!=WAIT_OBJECT_0,"old report cannot notify new epoch");
 // The next report belongs to the new epoch and must still deliver/signal normally.
 RAWMOUSE fresh{};fresh.lLastX=3;fresh.lLastY=-5;
 fresh.usButtonFlags=RI_MOUSE_LEFT_BUTTON_UP|RI_MOUSE_RIGHT_BUTTON_DOWN;
 rawmouse::AccumulateMouse(fresh);rawmouse::SignalNotification();rawmouse::Take(slot,&sample);
 require(sample.x==3&&sample.y==-5&&sample.wheel==0&&sample.buttons==2,
         "new epoch receives coherent movement and current buttons");
 require(WaitForSingleObject(event,0)==WAIT_OBJECT_0,"new report notifies new epoch");
 rawmouse::ReleaseSlot(slot);CloseHandle(event);
 if(pauseEarlierSlot)rawmouse::ReleaseSlot(earlier);
 // Do not carry physical held state between table cases.
 rawmouse::g_devices.ClearInput();
 std::printf("PASS: pre-lock %s (%s slot) isolates report data and notification\n",transition,pauseEarlierSlot?"earlier":"target");
}
static void AdmissionBeforeDecode() {
 const int slot=mif_test::AcquireConsumer();
 // A real foreground registration check occurs before decoding and the mask.
 // Pause at its existing Win32 lock boundary, so a late admission load is caught.
 rawmouse::g_window=reinterpret_cast<HWND>(1);rawmouse::g_legacySuppressed=true;
 watched=&rawmouse::g_registrationLock;entered=false;allowCommit=false;firstLock=true;
 fake::beforeSrwLock=&HoldProducer;
 std::thread producer(emit);WaitForProducer();
 rawmouse::Reset(slot);
 allowCommit=true;producer.join();fake::beforeSrwLock=nullptr;
 MouseSample sample{};rawmouse::Take(slot,&sample);
 require(sample.x==0&&sample.y==0,"report admission must precede decoding and mask selection");
 emit();rawmouse::Take(slot,&sample);
 require(sample.x==1&&sample.y==1,"post-reset admission still delivers after registration check");
 rawmouse::ReleaseSlot(slot);
 std::puts("PASS: report admission precedes foreground check, decoding and mask");
}
static void EpochExhaustion() {
 require(!rawmouse::CaptureStopped(),"capture remains healthy before epoch exhaustion");
 const int slot=mif_test::AcquireConsumer();
 // Seed only the clock, then exercise real lifecycle/admission/fallback APIs.
 rawmouse::g_consumerEpoch.store(rawmouse::kExhaustedEpoch-1);
 rawmouse::Reset(slot);
 require(rawmouse::CaptureStopped(),"epoch exhaustion requests native fallback");
 rawmouse::Reset(slot);rawmouse::SetConsumerEnabled(slot,true);
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 require(rawmouse::SetNotificationEvent(slot,event),"exhaustion event registered");
 emit();rawmouse::SignalNotification();MouseSample sample{};rawmouse::Take(slot,&sample);
 require(sample.x==0&&sample.y==0&&WaitForSingleObject(event,0)!=WAIT_OBJECT_0,
         "exhausted clock admits no data or notifications");
 rawmouse::ReleaseSlot(slot);CloseHandle(event);
 require(rawmouse::g_consumerEpoch.load()==rawmouse::kExhaustedEpoch,"epoch clock saturates permanently without ABA");
 std::puts("PASS: exhausted admission clock remains saturated and requests fallback");
}
int main(int argc,char** argv){
 rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::g_lastForegroundCheckTicks=1;
 if(argc==2&&std::strcmp(argv[1],"before-decode")==0){AdmissionBeforeDecode();return 0;}
 if(argc==2&&std::strcmp(argv[1],"exhaustion")==0){EpochExhaustion();return 0;}
 if(argc>=2){InFlightEpoch(argv[1],argc==3);return 0;}
 AdmissionBeforeDecode();
 for(const char* transition:{"reuse","reenable","reset","same-state","focus"}){InFlightEpoch(transition);InFlightEpoch(transition,true);}
#ifndef MIF_REPORT_COUNT
#define MIF_REPORT_COUNT 40000
#endif
 constexpr unsigned reports=MIF_REPORT_COUNT,consumers=4;
 int slots[consumers];for(auto& slot:slots)slot=mif_test::AcquireConsumer();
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
 entered=false;allowCommit=false;firstLock=true;
 int slot=mif_test::AcquireConsumer();watched=&rawmouse::g_accumulators[slot].lock;
 fake::afterSrwLock=&HoldProducer;
 std::thread inFlight(emit);
 WaitForProducer();
 std::atomic<bool> releaseStarted{false};
 auto reclaimer=std::async(std::launch::async,[&]{releaseStarted=true;rawmouse::ReleaseSlot(slot);return mif_test::AcquireConsumer();});
 while(!releaseStarted.load())std::this_thread::yield();
 require(reclaimer.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout,"slot cannot be reclaimed while a report still owns it");
 allowCommit=true;inFlight.join();
 require(reclaimer.get()==slot,"slot reuse after completed producer");
 fake::afterSrwLock=nullptr;
 MouseSample sample{};rawmouse::Take(slot,&sample);
 require(sample.x==0&&sample.y==0&&sample.buttons==0,"A03: old generation cannot contaminate reused slot");
 rawmouse::ReleaseSlot(slot);
 EpochExhaustion();
 std::printf("PASS: %u diagonal reports, four concurrent consumers, controlled in-flight slot reuse\n",reports);
}
