// Executes current production raw source. Windows boundaries are explicit test doubles.
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <limits>
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
static LONGLONG clockResult=0;
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
 void Initialize() {} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return clockResult;} }
namespace legacy { HWND TargetWindow(){return nullptr;} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){} }
static void require(bool value,const char* message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
static void reset(){
 for(int slot=0;slot<rawmouse::kMaxDevices;++slot)rawmouse::ReleaseSlot(slot);
 rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::g_lastForegroundCheckTicks=1;rawmouse::g_legacySuppressed=false;
 fake::afterExchange=nullptr;fake::beforeAdd=nullptr;fake::signalCount=0;fake::createEventCalls=0;
 fake::eventFailure=false;rawmouse::g_inputWasForeground=false;
}
static void emit(LONG x,LONG y,USHORT flags=0,USHORT data=0){RAWMOUSE m{};m.lLastX=x;m.lLastY=y;m.usButtonFlags=flags;m.usButtonData=data;rawmouse::AccumulateMouse(m);}
static unsigned readErrors=0;
static void readErrorSink(mif::Event e,unsigned n,unsigned,void*) noexcept {if(e==mif::Event::RawReadFailed)readErrors+=n;}
static MouseSample take(int slot){MouseSample s{};rawmouse::Take(slot,&s);return s;}
static void characterize(){
 reset();int a=mif_test::AcquireConsumer(),b=mif_test::AcquireConsumer();
 emit(7,-3);emit(-2,8);auto s=take(a);require(s.x==5&&s.y==5,"signed accumulation");
 s=take(b);require(s.x==5&&s.y==5,"isolated consumer totals");
 s=take(a);require(s.x==0&&s.y==0,"take drains once");
 emit(0,0,RI_MOUSE_LEFT_BUTTON_DOWN);emit(0,0,RI_MOUSE_LEFT_BUTTON_UP);
 require(take(a).buttons==1,"subframe click latched");require(take(a).buttons==0,"latch not repeated");
 emit(0,0,RI_MOUSE_BUTTON_5_DOWN);require(take(a).buttons==16,"side button down");
 require(take(a).buttons==16,"held button persists");emit(0,0,RI_MOUSE_BUTTON_5_UP);require(take(a).buttons==0,"side button up");
 emit(0,0,RI_MOUSE_WHEEL,120);emit(0,0,RI_MOUSE_WHEEL,static_cast<USHORT>(-240));require(take(a).wheel==-120,"signed wheel");
 emit(9,8);rawmouse::Reset(a);require(take(a).x==0,"reset movement");
 rawmouse::ReleaseSlot(a);require(mif_test::AcquireConsumer()==a,"sequential reuse");
 reset();for(int i=0;i<8;++i)require(mif_test::AcquireConsumer()==i,"slot capacity");require(mif_test::AcquireConsumer()==-1,"slot exhaustion");
 require(take(-1).x==0,"invalid slot zero");
 std::puts("PASS: characterization of movement, buttons, scroll and slots");
}
static void stress(){
 const int rates[]={125,250,500,1000,2000,4000,8000};
 for(int rate:rates){reset();int slots[8];for(int& slot:slots)slot=mif_test::AcquireConsumer();
  std::int64_t sx[8]{},sy[8]{};const int count=rate*60;
  for(int i=0;i<count;++i){emit(i%2?3:-1,i%2?-2:4);
   for(int c=0;c<8;++c)if((i+1)%(17+c*11)==0){auto s=take(slots[c]);sx[c]+=s.x;sy[c]+=s.y;}}
  for(int c=0;c<8;++c){auto s=take(slots[c]);sx[c]+=s.x;sy[c]+=s.y;require(sx[c]==count&&sy[c]==count,"multi-consumer conservation");}
  std::printf("PASS: synthetic %d Hz x 60 virtual seconds, %d reports, 8 consumers\n",rate,count);
 }
}
int main(int argc,char** argv){
 if(argc!=2) return 2;
 const char* name=argv[1];
 reset();
 if(std::strcmp(name,"characterization")==0){characterize();return 0;}
 if(std::strcmp(name,"stress")==0){stress();return 0;}
 if(std::strcmp(name,"startup_retry")==0){fake::threadFailure=true;require(!rawmouse::Start(),"failure setup");rawmouse::Start();require(fake::createThreadCalls==2,"A06: failed startup permanently consumes once flag");return 0;}
 else if(std::strcmp(name,"class_failure")==0){fake::classFailure=true;rawmouse::RawInputThread(nullptr);require(fake::windowCreates==0,"class failure never creates foreign window");return 0;}
 else if(std::strcmp(name,"window_failure")==0){fake::windowFailure=true;rawmouse::RawInputThread(nullptr);require(fake::classUnregisters==1&&fake::rawRegisterCalls==0,"window failure releases class");return 0;}
 else if(std::strcmp(name,"registration_failure")==0){fake::registrationFailure=true;fake::rawOwner=reinterpret_cast<HWND>(77);mif_test::RawCaptureFixture fixture;require(fixture.Start(),"registration failures leave the worker ready");const int slot=rawmouse::AcquireSlot();require(!rawmouse::SetConsumerEnabled(slot,true),"foreign registration refuses activation");rawmouse::ReleaseSlot(slot);fixture.Stop();require(fake::rawOwner==reinterpret_cast<HWND>(77)&&fake::windowDestroys==1&&fake::classUnregisters==1,"registration failure preserves owner and cleans resources");return 0;}
 else if(std::strcmp(name,"timer_failure")==0){fake::timerFailure=true;fake::rawOwner=reinterpret_cast<HWND>(77);fake::rawFlags=0x100;rawmouse::RawInputThread(nullptr);require(fake::rawOwner==reinterpret_cast<HWND>(77)&&fake::windowDestroys==1&&fake::classUnregisters==1,"timer failure preserves registration and releases resources");return 0;}
 else if(std::strcmp(name,"timer_failure_new_owner")==0){fake::timerFailure=true;fake::timerStealsRegistration=true;rawmouse::RawInputThread(nullptr);require(fake::rawOwner==reinterpret_cast<HWND>(99),"cleanup preserves third-party owner");return 0;}
 else if(std::strcmp(name,"cleanup_failure")==0){fake::timerFailure=true;fake::destroyFailure=true;rawmouse::RawInputThread(nullptr);auto n=fake::windowCreates;require(rawmouse::g_startup.State()==mif::InitState::Fallback&&!rawmouse::Start()&&fake::windowCreates==n,"failed cleanup blocks new generations");return 0;}
 int a=mif_test::AcquireConsumer();
 if(std::strcmp(name,"axis_snapshot")==0){emit(1,1);auto s=take(a);require(s.x==1&&s.y==1&&take(a).x==0,"A01: coherent diagonal drained exactly once");}
 else if(std::strcmp(name,"reset_buttons")==0){emit(0,0,RI_MOUSE_LEFT_BUTTON_DOWN);rawmouse::Reset(a);require(take(a).buttons==0,"A02: reset leaves held buttons");}
 else if(std::strcmp(name,"slot_generation")==0){emit(4,6);rawmouse::ReleaseSlot(a);emit(8,9);require(mif_test::AcquireConsumer()==a,"reuse setup");auto s=take(a);require(s.x==0&&s.y==0,"A03: reused slot excludes old state");}
 else if(std::strcmp(name,"overflow")==0){rawmouse::g_accumulators[a].x=INT32_MAX;emit(1,0);require(take(a).x>=0,"A04: accumulator wraps and reverses sign");}
 else if(std::strcmp(name,"notification_isolation")==0){int b=mif_test::AcquireConsumer();HANDLE first=CreateEventW(nullptr,TRUE,FALSE,nullptr),second=CreateEventW(nullptr,TRUE,FALSE,nullptr);require(rawmouse::SetNotificationEvent(a,first)&&rawmouse::SetNotificationEvent(b,second),"event setup");emit(1,1);rawmouse::SignalNotification();require(WaitForSingleObject(first,0)==WAIT_OBJECT_0&&WaitForSingleObject(second,0)==WAIT_OBJECT_0,"A05: second device replaces first notification");rawmouse::ReleaseSlot(a);rawmouse::ReleaseSlot(b);CloseHandle(first);CloseHandle(second);}
 else if(std::strcmp(name,"reset_latch")==0){emit(0,0,RI_MOUSE_LEFT_BUTTON_DOWN);rawmouse::Reset(a);require(take(a).buttons==0&&take(a).buttons==0,"reset clears both held and pending latch");}
 else if(std::strcmp(name,"overflow_conservation")==0){emit(INT32_MAX,INT32_MIN);emit(1,-1);auto first=take(a);auto second=take(a);require(first.x==INT32_MAX&&second.x==1&&first.y==INT32_MIN&&second.y==-1,"LONG chunks retain signed overflow remainder");}
 else if(std::strcmp(name,"inactive_take")==0){emit(3,4);rawmouse::ReleaseSlot(a);require(take(a).x==0&&take(a).y==0,"released slot cannot deliver stale movement");}
 else if(std::strcmp(name,"wm_cleanup")==0){rawmouse::RawInputWndProc(rawmouse::g_window,WM_INPUT,RIM_INPUT,0);require(fake::defaultRawCalls==1,"foreground WM_INPUT cleanup required even on read failure");}
 else if(std::strcmp(name,"short_mouse")==0){fake::rawReadable=true;fake::rawPacket.header.dwType=RIM_TYPEMOUSE;fake::rawPacket.header.dwSize=sizeof(RAWINPUTHEADER);fake::rawCopied=sizeof(RAWINPUTHEADER);rawmouse::ReadRawInput(nullptr);mif::DrainDiagnostics(readErrorSink,nullptr);require(readErrors==1,"truncated mouse payload must be diagnosed, not accepted as zero movement");}
 else if(std::strcmp(name,"bad_packet_size")==0){fake::rawReadable=true;fake::rawPacket.header.dwType=RIM_TYPEMOUSE;fake::rawPacket.header.dwSize=sizeof(RAWINPUT)+1;rawmouse::ReadRawInput(nullptr);mif::DrainDiagnostics(readErrorSink,nullptr);require(readErrors==1,"header size beyond returned bytes rejected");}
 else if(std::strcmp(name,"valid_mouse")==0){fake::rawReadable=true;fake::rawPacket.header.dwType=RIM_TYPEMOUSE;fake::rawPacket.header.dwSize=sizeof(RAWINPUT);fake::rawPacket.data.mouse.lLastX=7;fake::rawPacket.data.mouse.lLastY=-9;rawmouse::ReadRawInput(nullptr);auto sample=take(a);require(sample.x==7&&sample.y==-9,"complete mouse payload retains movement");}
 else if(std::strcmp(name,"bounded_burst")==0){fake::rawReadable=true;fake::rawPacket.header.dwType=RIM_TYPEMOUSE;fake::rawPacket.header.dwSize=sizeof(RAWINPUT);fake::queueBurst=true;fake::queuedRawMessages=1000;mif_test::EnsureRawCapture().RunQueuedMessages();require(fake::peeked==255&&fake::rawReads==256&&fake::defaultRawCalls==256&&fake::messageCalls==3,"raw burst must yield and clean all handled messages before control processing");}
 else if(std::strcmp(name,"qpc_focus_fallback")==0){clockResult=-1;fake::foregroundProcessId=2;emit(9,9);require(take(a).x==0,"QPC failure must still query and reject another process foreground");}
 else if(std::strcmp(name,"background_flush")==0){emit(9,8,RI_MOUSE_LEFT_BUTTON_DOWN);rawmouse::g_foreground=false;fake::foregroundProcessId=2;emit(3,4,RI_MOUSE_LEFT_BUTTON_UP);rawmouse::g_foreground=true;fake::foregroundProcessId=1;auto sample=take(a);require(sample.x==0&&sample.y==0&&sample.buttons==0,"observed focus loss clears old backlog and held buttons without reacquire");}
 else if(std::strcmp(name,"absolute_focus_epoch")==0){RAWMOUSE m{};m.usFlags=MOUSE_MOVE_ABSOLUTE;m.lLastX=100;m.lLastY=100;rawmouse::AccumulateMouse(m);m.lLastX=1000;m.lLastY=1000;rawmouse::AccumulateMouse(m);require(take(a).x>0,"absolute motion setup");rawmouse::g_foreground=false;fake::foregroundProcessId=2;rawmouse::AccumulateMouse(m);rawmouse::g_foreground=true;fake::foregroundProcessId=1;m.lLastX=60000;m.lLastY=60000;rawmouse::AccumulateMouse(m);auto sample=take(a);require(sample.x==0&&sample.y==0,"absolute baseline reestablished after focus loss");}
 else if(std::strcmp(name,"finite_backlog_boundary")==0){rawmouse::g_accumulators[a].x=(std::numeric_limits<LONGLONG>::max)();rawmouse::g_accumulators[a].y=(std::numeric_limits<LONGLONG>::min)();emit(1,-1);require(rawmouse::g_accumulators[a].x==(std::numeric_limits<LONGLONG>::max)()&&rawmouse::g_accumulators[a].y==(std::numeric_limits<LONGLONG>::min)(),"finite backlog saturates at 64-bit boundary without undefined overflow");}
 else if(std::strcmp(name,"wheel_backlog")==0){rawmouse::g_accumulators[a].wheel=INT32_MAX-50;emit(0,0,RI_MOUSE_WHEEL,120);require(take(a).wheel==INT32_MAX&&take(a).wheel==70,"wheel backlog retains excess beyond LONG range");}
 else if(std::strcmp(name,"read_error_diagnostic")==0){rawmouse::ReadRawInput(nullptr);mif::DrainDiagnostics(readErrorSink,nullptr);require(readErrors==1&&fake::fileWrites==0,"capture error only records counter");}
 else if(std::strcmp(name,"focus_release")==0){emit(0,0,RI_MOUSE_LEFT_BUTTON_DOWN);take(a);rawmouse::g_foreground=false;fake::foregroundProcessId=2;emit(0,0,RI_MOUSE_LEFT_BUTTON_UP);rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::Reset(a);require(take(a).buttons==0,"A07: background release discarded and held state survives reacquire");}
 else return 2;
 std::puts("PASS: acceptance");return 0;
}
