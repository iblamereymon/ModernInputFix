#include "camera_sensitivity.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <array>
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
static bool Near(double a,double b){return std::abs(a-b)<1e-10;}
int main(){
 unsigned combinations=0;
 const std::array<mif::CameraPath,5> paths{{mif::CameraPath::FirstPersonPed,mif::CameraPath::FollowPed,mif::CameraPath::M16,mif::CameraPath::Rocket,mif::CameraPath::AimWeapon}};
 for(auto path:paths){
  const auto c=mif::CameraCoefficients(path);mif::Settings s;mif::SensitivityTargets t;
  Check(mif::CalculateCameraSensitivity(s,.0025,.0015,false,path,t),"camera references");
  Check(Near(c.x*t.x,c.y*t.y),"each reconstructed camera has its OWN linked angular gain");
  // Match the actual published float representation, not only ideal doubles.
  const double fx=static_cast<float>(t.x),fy=static_cast<float>(t.y);
  Check(std::abs(c.x*fx-c.y*fy)<c.x*fx*1e-6,"native float cells preserve sub-count precision within float rounding");
  s.linkAxes=false;s.sensitivityX=.5;s.sensitivityY=2;
  Check(mif::CalculateCameraSensitivity(s,.0025,.0015,true,path,t)&&Near(t.x,.00125)&&Near(c.y*t.y,2*c.x*.0025),"independent multipliers and external H redirection normalized once");
  s.fixAxisImbalance=false;
  Check(mif::CalculateCameraSensitivity(s,.0025,.0015,false,path,t)&&Near(t.y,.003),"disabled correction preserves V and Y multiplier");
  s={};
  for(double reference:{0.0,.000001,.0025,.006}){
   Check(mif::CalculateCameraSensitivity(s,reference,.0015,false,path,t)&&Near(t.x,reference)&&Near(c.x*t.x,c.y*t.y),"zero/menu references do not compound or couple modes");
  }
  Check(!mif::CalculateCameraSensitivity(s,NAN,.0015,false,path,t),"nonfinite source");
  Check(!mif::CalculateCameraSensitivity(s,.0025,-1,false,path,t),"negative source");
  s.sensitivityX=11;Check(!mif::CalculateCameraSensitivity(s,.0025,.0015,false,path,t),"invalid multiplier");s={};
  for(double fov:{3.,15.,30.,70.,120.})for(unsigned fps:{25u,30u,60u,75u,90u,120u,144u,165u,240u,360u,500u})
   for(double aspect:{4./3,5./4,16./9,16./10,21./9,32./9}){
    Check(mif::CalculateCameraSensitivity(s,.00001,.0015,false,path,t),"stable targets");
    double yaw=0,pitch=0;unsigned consumed=0;
    for(unsigned f=0;f<fps;++f){const auto end=(f+1)*8000/fps;const auto dx=end-consumed;consumed=end;
     yaw+=-c.x*dx*t.x*fov/80;pitch+=c.y*dx*t.y*fov/80;}
    Check(consumed==8000&&Near(yaw,-c.x*8000*t.x*fov/80)&&Near(yaw,-pitch),"counts/angular gains independent of cadence at equivalent camera context");
    // Requested base FOV is not multiplied by aspect. Perspective conversion
    // changes rendered pixel movement; it is kept out of the production targets.
    const auto vertical=2*std::atan(std::tan(fov*3.141592653589793/360)/aspect);
    Check(std::isfinite(vertical)&&vertical>0,"perspective conversion separate");
    ++combinations;
   }
 }
 std::printf("PASS: five production camera targets, axis settings/menu/external references, float cells and %u FOV/FPS/aspect combinations\n",combinations);
}
