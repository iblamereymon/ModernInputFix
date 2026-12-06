// Runs the production capture/consumer pipeline under deterministic variable
// schedules. Angular checks use production targets; this is not a GTA run.
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#include "camera_sensitivity.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <array>
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
void Initialize(){} LONGLONG MicrosSince(LONGLONG b,LONGLONG* n){*n=100;return b?0:100;}}
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
int main(){
 mif::Settings settings;mif::PublishSettings(settings);unsigned scenarios=0;
 const int game=mif_test::AcquireConsumer(),other=mif_test::AcquireConsumer();
 const std::array<mif::CameraPath,5> paths{{mif::CameraPath::FirstPersonPed,mif::CameraPath::FollowPed,mif::CameraPath::M16,mif::CameraPath::Rocket,mif::CameraPath::AimWeapon}};
 for(auto path:paths)for(unsigned rate:{125u,250u,500u,1000u,2000u,4000u,8000u})for(unsigned scenario=0;scenario<7;++scenario){
  rawmouse::Reset(game);rawmouse::Reset(other);std::uint64_t now=0;unsigned emitted=0,frames=0,rng=12345;
  long long expectedX=0,expectedY=0,gotX=0,gotY=0,otherX=0,otherY=0;
  double expectedYaw=0,expectedPitch=0,yaw=0,pitch=0;
  const auto gain=mif::CameraCoefficients(path);
  while(now<2000000){
   unsigned fps=60;
   if(scenario<4){const unsigned pairs[][2]={{30,144},{144,30},{60,240},{240,60}};fps=pairs[scenario][now<1000000?0:1];}
   else if(scenario==4){rng=rng*1664525u+1013904223u;fps=25+rng%476;}
   else if(scenario==5)fps=500;else fps=25;
   auto dt=1000000u/fps;if(scenario==5&&frames%47==0)dt=180000;
   now=(std::min)(now+dt,std::uint64_t{2000000});
   const unsigned target=static_cast<unsigned>(now*rate/1000000);
   const float fov=frames<9?70.f:frames<21?30.f:15.f;
   // A menu reference changes between frames; no feedback from scaled cells.
   const double reference=now<1000000?.00001:.00002;
   mif::SensitivityTargets t;
   Check(mif::CalculateCameraSensitivity(settings,reference,.0015,false,path,t),"targets");
   for(;emitted<target;++emitted){
    RAWMOUSE packet{};packet.lLastX=static_cast<LONG>((emitted*7)%23)-11;packet.lLastY=-packet.lLastX;
    rawmouse::AccumulateMouse(packet,reinterpret_cast<HANDLE>(1));
    expectedX+=packet.lLastX;expectedY+=packet.lLastY;
    expectedYaw+=-gain.x*packet.lLastX*t.x*fov/80;
    expectedPitch+=gain.y*packet.lLastY*t.y*fov/80;
   }
   MouseSample m;rawmouse::Take(game,&m);gotX+=m.x;gotY+=m.y;
   yaw+=-gain.x*m.x*t.x*fov/80;pitch+=gain.y*m.y*t.y*fov/80;
   rawmouse::Take(game,&m);Check(m.x==0&&m.y==0,"no replay on empty frame/read");
   if(frames%7==0){rawmouse::Take(other,&m);otherX+=m.x;otherY+=m.y;}
   ++frames;
  }
  MouseSample m;rawmouse::Take(other,&m);otherX+=m.x;otherY+=m.y;
  Check(emitted==2*rate&&gotX==expectedX&&gotY==expectedY&&otherX==gotX&&otherY==gotY,"all counts reach both consumers exactly once");
  Check(std::abs(yaw-expectedYaw)<1e-10&&std::abs(pitch-expectedPitch)<1e-10,"angular sums preserved under variable FPS and FOV/menu contexts");
  Check(std::abs(yaw-pitch)<1e-10,"diagonal linked angular gains match per routine");++scenarios;
 }
 rawmouse::ReleaseSlot(game);rawmouse::ReleaseSlot(other);
 std::printf("PASS: %u production capture/consumer scenarios, five camera gains, seven report rates, variable frames, spikes, zoom/reference changes\n",scenarios);
}
