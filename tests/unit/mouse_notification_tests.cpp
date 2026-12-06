#include <cstdio>
#include <cstdlib>
#include "directinput_device_stub.h"
#include "mouse_format_fixture.h"
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#ifndef MIF_MOUSE_SOURCE_PATH
#define MIF_MOUSE_SOURCE_PATH "../../src/mouse_device.cpp"
#endif
#include MIF_MOUSE_SOURCE_PATH
namespace inputclock {
void Initialize() {}
LONGLONG MicrosSince(LONGLONG,LONGLONG* now) { *now=1;return 0; }
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept { return end-start; }
}
namespace legacy { HWND TargetWindow(){return nullptr;} void SetTargetWindow(HWND){} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){} }
static void require(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
int main(){
 mif_test::EnsureRawCapture();
 rawmouse::g_foreground=true;fake::foregroundProcessId=1;rawmouse::g_lastForegroundCheckTicks=1;
 TestDirectInput inner;auto* proxy=new RawMouseDevice(&inner,false);
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 inner.eventResult=DIERR_INVALIDPARAM;
 require(proxy->SetEventNotification(event)==DIERR_INVALIDPARAM,"inner error propagated before raw publication");
 RAWMOUSE packet{};packet.lLastX=1;rawmouse::AccumulateMouse(packet);rawmouse::SignalNotification();
 require(WaitForSingleObject(event,0)!=WAIT_OBJECT_0,"rejected event was never published to capture");
 inner.eventResult=DI_OK;require(proxy->SetEventNotification(event)==DI_OK,"valid event registration");
 MouseFormatFixture fixture;const auto& format=fixture.format;
 require(proxy->SetDataFormat(&format)==DI_OK&&proxy->Acquire()==DI_OK,"acquire proxy");
 unsigned calls=inner.eventCalls;
 require(proxy->SetEventNotification(nullptr)==DIERR_ACQUIRED&&inner.eventCalls==calls,"acquired change rejected without touching inner registration");
 require(proxy->Unacquire()==DI_OK,"unacquire proxy");
 HANDLE replacement=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 fake::duplicateFailure=true;
 require(FAILED(proxy->SetEventNotification(replacement)),"duplicate failure returned to caller");
 fake::duplicateFailure=false;
 require(inner.selectedEvent==event,"inner registration rolled back after raw registration failure");
 rawmouse::AccumulateMouse(packet);rawmouse::SignalNotification();
 require(WaitForSingleObject(replacement,0)!=WAIT_OBJECT_0,"failed replacement not selected");
 require(proxy->SetEventNotification(nullptr)==DI_OK,"notification removed before caller closes handle");
 require(proxy->Release()==0&&inner.releaseCalls==1,"destruction releases inner exactly once");
 CloseHandle(event);CloseHandle(replacement);
 require(fake::LiveEventHandles()==0,"proxy releases every owned notification handle");
 std::puts("PASS: actual proxy notification HRESULT, publication, acquired rejection, rollback and destruction");
}
