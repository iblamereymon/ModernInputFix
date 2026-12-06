// Actual capture and consumption source + source-derived angular formula.
// This is a host integration fixture, not execution of GTA's camera machine code.
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#include "camera_sensitivity.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
void Initialize(){} LONGLONG MicrosSince(LONGLONG before,LONGLONG* now){*now=100;return before?0:100;}}
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void Check(bool v){if(!v)std::abort();}
int main(){
 mif::Settings settings;settings.sensitivity=true;mif::PublishSettings(settings);
 const int first=mif_test::AcquireConsumer(),second=mif_test::AcquireConsumer();unsigned cases=0;
 for(unsigned hz:{125u,250u,500u,1000u,2000u,4000u,8000u})for(unsigned fps:{25u,30u,60u,75u,90u,120u,144u,165u,240u,360u,500u}){
  rawmouse::Reset(first);rawmouse::Reset(second);unsigned emitted=0;std::int64_t totalX=0,totalY=0,auxX=0,auxY=0;
  double yaw=0,pitch=0; mif::SensitivityTargets t;
  Check(mif::CalculateCameraSensitivity(settings,.000001,.0015,false,mif::CameraPath::Rocket,t));
  for(unsigned frame=0;frame<fps;++frame){const unsigned target=(frame+1)*hz/fps;
   for(;emitted<target;++emitted){RAWMOUSE r{};
    // Tiny, signed diagonal packets: totals independent of polling rate.
    const auto cumulative=[](unsigned i,unsigned rate){return static_cast<LONG>(i*2400/rate);};
    r.lLastX=cumulative(emitted+1,hz)-cumulative(emitted,hz);if(emitted%2)r.lLastX=-r.lLastX;
    r.lLastY=-r.lLastX;rawmouse::AccumulateMouse(r);
   }
   MouseSample sample;rawmouse::Take(first,&sample);totalX+=sample.x;totalY+=sample.y;
   yaw+=-3*sample.x*t.x*70/80;pitch+=4*sample.y*t.y*70/80;
   if(frame%3==0){rawmouse::Take(second,&sample);auxX+=sample.x;auxY+=sample.y;}
  }
  MouseSample rest;rawmouse::Take(second,&rest);auxX+=rest.x;auxY+=rest.y;
  Check(emitted==hz&&auxX==totalX&&auxY==totalY);
  Check(std::abs(yaw-(-3*totalX*t.x*70/80))<1e-12&&std::abs(yaw-pitch)<1e-12);
  rawmouse::Take(first,&rest);Check(rest.x==0&&rest.y==0);++cases;
 }
 rawmouse::ReleaseSlot(first);rawmouse::ReleaseSlot(second);
 auto s=mif::ParseSettings("[Performance]\nLowLatencyMode=0\n[Debug]\nLogLatencyStatistics=1\n");
 Check(!s.lowLatencyMode&&s.logLatencyStatistics&&s.issues==0);
 std::printf("PASS: %u capture/consume/angular integrations, 7 polling rates, 11 frame cadences, independent consumers, no replay\n",cases);
}
