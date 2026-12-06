// Real raw source, with owned event-object semantics at the Windows boundary.
#include <cstdio>
#include <cstdlib>
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
 void Initialize() {} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return 0;} }
namespace legacy { HWND TargetWindow(){return nullptr;} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){} }
static void require(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
static void emit(){RAWMOUSE m{};m.lLastX=1;m.lLastY=1;rawmouse::AccumulateMouse(m);rawmouse::SignalNotification();}
int main(){
 rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::g_lastForegroundCheckTicks=1;
 int a=mif_test::AcquireConsumer(),b=mif_test::AcquireConsumer();
 HANDLE first=CreateEventW(nullptr,TRUE,FALSE,nullptr),second=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 require(rawmouse::SetNotificationEvent(a,first),"register first consumer");
 require(rawmouse::SetNotificationEvent(b,second),"register second consumer");
 emit();
 require(WaitForSingleObject(first,0)==WAIT_OBJECT_0&&WaitForSingleObject(second,0)==WAIT_OBJECT_0,"A05: both consumer events signaled");
 unsigned signaled=fake::signalCount;
 require(rawmouse::SetNotificationEvent(a,nullptr),"unregister first");
 emit();require(fake::signalCount==signaled+1,"unregister one cannot clear the other");
 fake::duplicateFailure=true;
 require(!rawmouse::SetNotificationEvent(b,first),"duplicate failure reported");
 fake::duplicateFailure=false;
 signaled=fake::signalCount;emit();require(fake::signalCount==signaled+1,"failed replacement preserves valid event");
 require(CloseHandle(second)!=FALSE,"caller closes its own handle");
 signaled=fake::signalCount;emit();require(fake::signalCount==signaled+1,"owned duplicate survives caller handle close");
 rawmouse::ReleaseSlot(b);signaled=fake::signalCount;emit();require(fake::signalCount==signaled,"released slot cannot signal stale event");
 require(mif_test::AcquireConsumer()==b,"slot reused");emit();require(fake::signalCount==signaled,"reused slot inherits no event");
 rawmouse::ReleaseSlot(a);rawmouse::ReleaseSlot(b);CloseHandle(first);
 require(fake::LiveEventHandles()==0,"all original and owned event handles closed");
 int retrySlot=mif_test::AcquireConsumer();
 HANDLE oldEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr),newEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 require(rawmouse::SetNotificationEvent(retrySlot,oldEvent),"cleanup fault setup");
 fake::closeFailure=true;
 require(!rawmouse::SetNotificationEvent(retrySlot,newEvent),"failed close rejects replacement");
 const auto retained=fake::LiveEventHandles();
 require(!rawmouse::SetNotificationEvent(retrySlot,newEvent)&&fake::LiveEventHandles()==retained,"repeated cleanup failure cannot grow owned handles");
 fake::closeFailure=false;
 require(rawmouse::SetNotificationEvent(retrySlot,nullptr),"retry cleans every retained handle");
 rawmouse::ReleaseSlot(retrySlot);CloseHandle(oldEvent);CloseHandle(newEvent);
 require(fake::LiveEventHandles()==0,"no orphan after simultaneous old/candidate close failures");
 const int retiring=mif_test::AcquireConsumer(), peer=mif_test::AcquireConsumer();
 HANDLE callerEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 require(rawmouse::SetNotificationEvent(retiring,callerEvent),"release retry setup");
 fake::closeFailure=true;
 rawmouse::ReleaseSlot(retiring);
 rawmouse::ReleaseSlot(retiring);
 require(fake::LiveEventHandles()==2&&!rawmouse::ConsumerActive(retiring),
         "failed release retains one owned duplicate and revokes admission");
 fake::closeFailure=false;
 require(CloseHandle(callerEvent),"caller closes original after failed release");
 rawmouse::ReleaseSlot(retiring);
 require(fake::LiveEventHandles()==0,"repeated release retries closing the retained duplicate");
 emit();
 MouseSample sample;
 require(!rawmouse::Take(retiring,&sample)&&rawmouse::Take(peer,&sample)&&sample.x==1,
         "cleanup retry leaves released slot inactive and peer receiving");
 rawmouse::ReleaseSlot(peer);
 std::puts("PASS: notification isolation, duplication failure, lifetime, unregister and reuse");
}
