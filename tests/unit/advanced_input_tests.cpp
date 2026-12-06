#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "raw_capture_fixture.h"
#include "parked_writer.h"
#include "../../src/raw_input.cpp"
#include "latency_metrics.h"
#include "sensitivity_fix.h"
#include <cmath>
static LONGLONG clockNow=1000;
static unsigned clockCalls=0;
BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
    frequency->QuadPart = 1000000;
    return TRUE;
}
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
void Initialize(){} LONGLONG MicrosSince(LONGLONG before,LONGLONG* now){++clockCalls;*now=clockNow;return before?clockNow-before:0;}}
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
int main(int argc,char** argv){
 if(argc!=2)return 2;
 if(!std::strcmp(argv[1],"sensitivity_refresh")){
  mif::SensitivityTracker tracker;mif::Settings settings;settings.linkAxes=false;settings.sensitivityX=.5;settings.sensitivityY=2;
  mif::SensitivityTargets t;
  Check(tracker.Refresh(settings,.0025,.0015,false,t)==mif::SensitivityRefresh::Changed,"first sensitivity publication");
  Check(t.x==.00125&&t.y==.005,"independent configured targets");
  for(unsigned i=0;i<10000;++i)Check(tracker.Refresh(settings,.0025,.0015,false,t)==mif::SensitivityRefresh::Unchanged,"stable menu sources need no publication");
  Check(tracker.Refresh(settings,.003,.0015,false,t)==mif::SensitivityRefresh::Changed&&t.x==.0015&&t.y==.006,"menu slider changes reference, without multiplying old targets");
  settings.linkAxes=true;Check(tracker.Refresh(settings,.003,.0015,false,t)==mif::SensitivityRefresh::Changed&&t.y==.0015,"LinkAxes change invalidates cache");
  settings.fixAxisImbalance=false;Check(tracker.Refresh(settings,.003,.0015,false,t)==mif::SensitivityRefresh::Changed&&t.y==.00075,"original Y reference preserved");
  Check(tracker.Refresh(settings,.003,.0015,true,t)==mif::SensitivityRefresh::Changed&&t.y==.0015,"recognized scalar correction not duplicated");
  Check(tracker.Refresh(settings,NAN,.0015,true,t)==mif::SensitivityRefresh::Invalid,"invalid source rejected");
 }else if(!std::strcmp(argv[1],"thread_control")){
  mif::Settings settings;settings.bufferedInput=true;mif::PublishSettings(settings);
  const int slot=mif_test::AcquireConsumer();boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=40;
  boundary::rawBufferCount=700;boundary::rawBufferOffset=0;boundary::rawBuffer.assign(700*40,0);
  for(unsigned i=0;i<700;++i){auto* p=boundary::rawBuffer.data()+i*40;const unsigned size=40;const int x=3,y=-7;std::memcpy(p+4,&size,4);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);}
  fake::streamRawMessages=true;fake::streamTimerPending=true;
  mif_test::EnsureRawCapture().RunQueuedMessages();MouseSample sample;rawmouse::Take(slot,&sample);
  Check(sample.x==2100&&sample.y==-4900,"message-loop burst/current message consumed exactly once");
  Check(fake::rawReads==2&&boundary::bufferCalls==7&&fake::defaultRawCalls==2,"two current reads plus seven batched calls own disjoint reports");
  Check(fake::streamTimerDispatches==1&&fake::streamRemainingAtControl==291,"pending control dispatched before unbounded input stream can starve it");
  rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"full_burst")||!std::strcmp(argv[1],"batch_then_error")){
  const bool fail=!std::strcmp(argv[1],"batch_then_error");
  const int slot=mif_test::AcquireConsumer();boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=40;
  boundary::rawBufferCount=700;boundary::rawBuffer.assign(700*40,0);rawmouse::g_bufferedActive=true;
  for(unsigned i=0;i<700;++i){auto* p=boundary::rawBuffer.data()+i*40;const unsigned size=40;const int x=3,y=-7;
    const USHORT flags=i%4==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i%4==1?RI_MOUSE_RIGHT_BUTTON_UP:i%4==2?RI_MOUSE_WHEEL:RI_MOUSE_HWHEEL;
    const SHORT wheel=-120;
    std::memcpy(p+4,&size,4);std::memcpy(p+20,&flags,2);std::memcpy(p+22,&wheel,2);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);
  }
  if(fail)boundary::failBufferCall=2;
  rawmouse::DrainBufferedInput();
  Check(boundary::bufferCalls==(fail?2u:4u),"drain is bounded at four full buffers or first error");
  Check(boundary::rawBufferCount==(fail?598u:292u),"only returned packets consumed by buffer API");
  MouseSample sample;rawmouse::Take(slot,&sample);const unsigned first=fail?102:408;
  Check(sample.x==static_cast<LONG>(first*3)&&sample.y==-static_cast<LONG>(first*7)&&sample.buttons==2,"first burst delivered once with right-button latch");
  Check(!rawmouse::g_captureFault&&rawmouse::g_bufferedActive==!fail,"pre-consumption API error selects individual path without faulting valid published prefix");
  if(!fail){rawmouse::DrainBufferedInput();MouseSample rest;rawmouse::Take(slot,&rest);
    Check(sample.x+rest.x==2100&&sample.y+rest.y==-4900,"second message-loop drain preserves all 700 reports");
    Check(sample.wheel+rest.wheel==-21000&&sample.horizontalWheel+rest.horizontalWheel==-21000,"both wheel axes preserved across multiple batches");
    Check(boundary::bufferCalls==7&&boundary::rawBufferCount==0,"drain stops immediately on partial final batch");}
  rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"growth")){
  const int slot=mif_test::AcquireConsumer();rawmouse::g_bufferedActive=true;
  const unsigned size=40;boundary::rawBuffer.assign(200*size,0);boundary::rawBufferCount=200;
  for(unsigned i=0;i<200;++i){auto* p=boundary::rawBuffer.data()+i*size;const int x=i%2?3:-7,y=-x;
   std::memcpy(p+4,&size,4);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);}
  rawmouse::DrainBufferedInput();MouseSample m;rawmouse::Take(slot,&m);
  Check(m.x==-400&&m.y==400&&rawmouse::g_bufferedActive&&!rawmouse::g_captureFault,"insufficient buffer retries without dropping or replaying reports");
  Check(rawmouse::g_batchCapacity==8192&&boundary::bufferCalls==2,"storage grows once and remains reusable");
  Check(reinterpret_cast<std::uintptr_t>(rawmouse::BatchStorage())%8==0,"grown buffer preserves WOW64 alignment");
  rawmouse::Take(slot,&m);Check(m.x==0&&m.y==0,"grown batch consumed once");rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"clock_budget")){
  mif::Settings settings;mif::PublishSettings(settings);const int slot=mif_test::AcquireConsumer();
  rawmouse::g_bufferedActive=true;boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=40;
  boundary::rawBufferCount=1000;boundary::rawBuffer.assign(1000*40,0);
  for(unsigned i=0;i<1000;++i){const unsigned size=40;const int x=1,y=-1;auto* p=boundary::rawBuffer.data()+i*40;std::memcpy(p+4,&size,4);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);}
  clockCalls=0;rawmouse::DrainBufferedInput();
  Check(clockCalls==4,"one start plus three inter-batch clocks, no clock after hard batch cap");
  MouseSample sample;rawmouse::Take(slot,&sample);Check(sample.x==408&&sample.y==-408,"clock optimization preserves completed batches");rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"malformed_loss")){
  mif::Settings settings;mif::PublishSettings(settings);const int slot=mif_test::AcquireConsumer();RAWMOUSE prefix{};prefix.lLastX=7;prefix.lLastY=-9;rawmouse::AccumulateMouse(prefix);
  rawmouse::g_bufferedActive=true;boundary::rawBuffer.assign(80,0);boundary::rawBufferCount=2;
  const unsigned size=40;std::memcpy(boundary::rawBuffer.data()+4,&size,4);const int x=123;std::memcpy(boundary::rawBuffer.data()+28,&x,4);
  rawmouse::ReadBufferedBatch();MouseSample sample;
  Check(!rawmouse::Take(slot,&sample)&&rawmouse::g_captureFault&&!rawmouse::g_bufferedActive,
        "consumed malformed batch withdraws the faulted stream");
  {
    auto& accumulator=rawmouse::g_accumulators[slot];rawmouse::SlotLock lock(accumulator);
    Check(accumulator.x==7&&accumulator.y==-9,"consumed malformed batch cannot replay prefix or erase prior published counts");
  }
  unsigned discarded=0;mif::DrainDiagnostics([](mif::Event e,unsigned count,unsigned,void* p)noexcept {if(e==mif::Event::DiscardedReports)*static_cast<unsigned*>(p)+=count;},&discarded);
  Check(discarded==2,"potential lost batch count reported with statistics disabled");rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"adaptive")){
  const int slot=mif_test::AcquireConsumer();rawmouse::g_bufferedActive=true;
  boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=40;boundary::rawBufferCount=3000;boundary::rawBuffer.assign(3000*40,0);
  for(unsigned i=0;i<3000;++i){auto* p=boundary::rawBuffer.data()+i*40;const unsigned size=40;const int x=3,y=-7;
   std::memcpy(p+4,&size,4);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);}
  rawmouse::DrainBufferedInput();Check(boundary::bufferCalls==4&&rawmouse::g_drainBudget.BatchLimit()==8,"backlog expands next drain");
  rawmouse::DrainBufferedInput();Check(boundary::bufferCalls==12&&rawmouse::g_drainBudget.BatchLimit()==16,"eight batches next cycle, still bounded");
  while(boundary::rawBufferCount)rawmouse::DrainBufferedInput();
  MouseSample m;rawmouse::Take(slot,&m);Check(m.x==9000&&m.y==-21000,"adaptive draining conserves all counts");
  Check(rawmouse::g_drainBudget.BatchLimit()==4,"partial final batch resets budget");rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"notification_fast_path")){
  const int slot=mif_test::AcquireConsumer();RAWMOUSE m{};m.lLastX=1;rawmouse::AccumulateMouse(m);
  unsigned locks=0;static unsigned* counter=nullptr;counter=&locks;fake::afterSrwLock=[](SRWLOCK*){++*counter;};
  rawmouse::SignalNotification();Check(locks==0,"no subscriber means no notification accumulator lock");
  fake::afterSrwLock=nullptr;HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
  Check(rawmouse::SetNotificationEvent(slot,event),"subscribe");
  Check((rawmouse::g_notificationMask.load()&(1u<<slot))!=0,"subscriber mask published");
  Check(rawmouse::SetNotificationEvent(slot,nullptr),"unsubscribe");
  Check((rawmouse::g_notificationMask.load()&(1u<<slot))==0,"subscriber mask cleared");
  rawmouse::ReleaseSlot(slot);CloseHandle(event);
 }else if(!std::strcmp(argv[1],"device_cache")){
  mif::PhysicalDevices d;bool duplicate=false;for(unsigned i=0;i<64;++i)Check(d.Arrive(i,duplicate)&&!duplicate,"fill devices");
  for(unsigned i=0;i<10000;++i){const auto r=d.Update(63,false,false,3,-7,0,0,0,0);Check(r.accepted&&r.device==63&&r.x==3&&r.y==-7,"cached device maintains slot/counts");}
  std::size_t removed=0;Check(d.Remove(63,removed)&&removed==63,"hot cached device removed");
  auto r=d.Update(999,false,false,-2,9,1,0,0,0);Check(r.accepted&&r.device==63&&r.held==1,"removed cached slot can be reused safely");
  Check(d.Remove(999,removed)&&d.Held()==0,"cached reuse releases buttons");
  r=d.Update(0,false,false,1,2,0,0,0,0);Check(r.device==0&&r.held==0,"cache cannot alias another device");
 }else if(!std::strcmp(argv[1],"read_fault")){
  const int slot=mif_test::AcquireConsumer();
  rawmouse::ReadRawInput(nullptr);Check(rawmouse::CaptureStopped(),"consumed WM_INPUT read failure must request native recovery, not silently return empty Raw success");
  rawmouse::ReleaseSlot(slot);
 }else if(!std::strcmp(argv[1],"histogram")){
  mif::LatencyHistogram h;for(unsigned i=0;i<100;++i)h.Record(i);
  auto s=h.Snapshot();Check(s.count==100&&s.sumUs==4950&&s.maximumUs==99,"histogram count/sum/max");
  Check(s.PercentileUpper(50)==63&&s.PercentileUpper(95)==127&&s.PercentileUpper(99)==127,"quantile bucket upper bounds");
  h.Record(UINT_MAX);s=h.Snapshot();Check(s.sumSaturated&&s.maximumUs==UINT_MAX&&s.PercentileUpper(100)==UINT_MAX,"saturated telemetry is explicit and cannot wrap");
 }else if(!std::strcmp(argv[1],"age")){
  mif::Settings s;s.logInputStatistics=true;mif::PublishSettings(s);
  Check(diagnostics_fixture::StartParkedDiagnostics(s),"effective input and latency statistics");
  const int slot=mif_test::AcquireConsumer();
  RAWMOUSE m{};m.lLastX=3;m.lLastY=-7;rawmouse::AccumulateMouse(m);clockNow+=40;rawmouse::AccumulateMouse(m);clockNow+=60;
  MouseSample sample;rawmouse::Take(slot,&sample);Check(sample.x==6&&sample.y==-14,"timing does not change counts");
  auto oldest=mif::InputLatency(mif::LatencyMetric::OldestInputAge).Snapshot();auto newest=mif::InputLatency(mif::LatencyMetric::NewestInputAge).Snapshot();
  Check(mif::InputLatency(mif::LatencyMetric::OldestPublicationAge).Snapshot().maximumUs==100,"publication timestamp is coherent with accumulator lifecycle");
  Check(oldest.count==1&&oldest.maximumUs==100&&newest.maximumUs==60,"oldest/newest capture entry ages");
  rawmouse::Reset(slot);clockNow+=100;rawmouse::Take(slot,&sample);Check(mif::InputLatency(mif::LatencyMetric::OldestInputAge).Snapshot().count==1,"reset excludes stale timing");
  rawmouse::ReleaseSlot(slot);
 }else return 2;
 std::puts("PASS: advanced input acceptance");
}
