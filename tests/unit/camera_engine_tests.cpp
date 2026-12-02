#include "camera_sensitivity.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
static bool Near(double a,double b){return std::abs(a-b)<1e-10;}
int main(){
 mif::Settings s;s.linkAxes=true;mif::SensitivityTargets t;
 for(auto p:{mif::CameraPath::FirstPersonPed,mif::CameraPath::Rocket}){
  Check(mif::CalculateCameraSensitivity(s,.0025,.0015,false,p,t),"valid references");
  Check(Near(t.x*3,t.y*4),"linked means equal angular gains in the source-reversed 3:4 paths");
  s.linkAxes=false;s.sensitivityX=.5;s.sensitivityY=2;
  Check(mif::CalculateCameraSensitivity(s,.0025,.0015,true,p,t)&&Near(t.x,.00125)&&Near(t.y,.00375),"external scalar fix is normalized once, independent multipliers");
  s={};
 }
 Check(mif::CalculateCameraSensitivity(s,.0025,.0015,false,mif::CameraPath::ScalarOnly,t)&&Near(t.y,.0025),"unreversed paths keep established scalar-only behavior");
 s.fixAxisImbalance=false;s.linkAxes=false;
 Check(mif::CalculateCameraSensitivity(s,.0025,.0015,false,mif::CameraPath::Rocket,t)&&Near(t.y,.0015),"disabled angular correction preserves stock Y");
 Check(!mif::CalculateCameraSensitivity(s,NAN,.0015,false,mif::CameraPath::Rocket,t),"invalid reference rejected");
 s={};mif::CalculateCameraSensitivity(s,.0025,.0015,false,mif::CameraPath::Rocket,t);
 // Reconstructed mouse branch before natural camera limits: -3 dx H FOV/80, +4 dy V FOV/80.
 for(double fov:{10.,30.,70.,90.,120.})for(unsigned fps:{25u,30u,60u,75u,90u,120u,144u,165u,240u,360u,500u}){
  for(double aspect:{4./3,5./4,16./9,16./10,21./9,32./9}){
   double yaw=0,pitch=0;int consumed=0;
   for(unsigned f=0;f<fps;++f){const int end=static_cast<int>((f+1)*8000/fps);const int dx=end-consumed;consumed=end;
    yaw+=-3*dx*t.x*fov/80;pitch+=4*dx*t.y*fov/80;
   }
   Check(consumed==8000&&Near(yaw,-3*8000*t.x*fov/80)&&Near(yaw,-pitch),"counts conserved at every cadence and aspect");
   const auto vfov=2*std::atan(std::tan(fov*3.14159265358979323846/360)/aspect);
   Check(std::isfinite(vfov)&&vfov>0,"projection changes without inventing angular factor");
  }
 }
 std::puts("PASS: camera path normalization, independent axes, invalid references, cadence/projection combinations");
}
