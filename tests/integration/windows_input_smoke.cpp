// Actual Windows headers, SRW locks and event handles. No test/support includes.
// Foreground/time and legacy posting are deliberately isolated; no GTA or hooks.
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include "../../src/raw_input.cpp"
namespace inputclock { void Initialize() {} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return 0;} }
namespace legacy { HWND TargetWindow(){return nullptr;} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){} }
int main(){
 mif::Settings isolated;isolated.fixAltTab=false;mif::PublishSettings(isolated);
 static_assert(sizeof(void*)==4,"Windows x86 smoke");
 rawmouse::g_foreground=true;rawmouse::g_lastForegroundCheckTicks=1;
 int slots[2]={rawmouse::AcquireSlot(),rawmouse::AcquireSlot()};
 if(slots[0]<0||slots[1]<0)return 1;
 std::atomic<bool> done{false};std::atomic<unsigned> errors{0};
 LONGLONG sums[2]{};std::vector<std::thread> readers;
 for(unsigned i=0;i<2;++i)readers.emplace_back([&,i]{
  do{MouseSample sample{};rawmouse::Take(slots[i],&sample);if(sample.x!=sample.y)++errors;sums[i]+=sample.x;}while(!done.load());
  MouseSample sample{};rawmouse::Take(slots[i],&sample);if(sample.x!=sample.y)++errors;sums[i]+=sample.x;
 });
 for(unsigned i=0;i<40000;++i){RAWMOUSE packet{};packet.lLastX=1;packet.lLastY=1;rawmouse::AccumulateMouse(packet);}
 done=true;for(auto& reader:readers)reader.join();
 if(errors||sums[0]!=40000||sums[1]!=40000)return 1;
 HANDLE first=CreateEventW(nullptr,FALSE,FALSE,nullptr),second=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 if(!first||!second||!rawmouse::SetNotificationEvent(slots[0],first)||!rawmouse::SetNotificationEvent(slots[1],second))return 1;
 RAWMOUSE packet{};packet.lLastX=1;rawmouse::AccumulateMouse(packet);rawmouse::SignalNotification();
 if(WaitForSingleObject(first,0)!=WAIT_OBJECT_0||WaitForSingleObject(second,0)!=WAIT_OBJECT_0)return 1;
 if(!rawmouse::SetNotificationEvent(slots[0],nullptr))return 1;
 rawmouse::AccumulateMouse(packet);rawmouse::SignalNotification();
 if(WaitForSingleObject(first,0)!=WAIT_TIMEOUT||WaitForSingleObject(second,0)!=WAIT_OBJECT_0)return 1;
 rawmouse::ReleaseSlot(slots[0]);rawmouse::ReleaseSlot(slots[1]);
 if(!CloseHandle(first)||!CloseHandle(second))return 1;
 std::puts("PASS: actual Windows x86 SRW/event input smoke; foreground policy and GTA not tested");
}
