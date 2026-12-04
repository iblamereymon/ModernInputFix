#include "camera_probe.h"
#include "config.h"
#include <cstdio>
#include <cstdlib>
static void Check(bool v){if(!v)std::abort();}
struct Memory {unsigned reads=0;bool fail=false,change=false;float fov=70,aspect=16.f/9,step=.5f;};
static bool Read(std::uintptr_t address,void* data,std::size_t bytes,void* p) noexcept {
 auto& m=*static_cast<Memory*>(p);if(m.fail)return false;
 if(address==0xB6F028+0x59){*static_cast<unsigned char*>(data)=m.change&&m.reads++?2:1;return true;}
 if(address==0xB6F028+0x174+0x238){Check(bytes==0xC0);std::memset(data,0,bytes);auto* b=static_cast<unsigned char*>(data);const std::uint16_t mode=7;const float yaw=1.2f,pitch=-.2f;std::memcpy(b+0xC,&mode,2);std::memcpy(b+0xBC,&yaw,4);std::memcpy(b+0xAC,&pitch,4);std::memcpy(b+0xB4,&m.fov,4);return true;}
 if(address==0xC3EFA4){std::memcpy(data,&m.aspect,4);return true;}
 if(address==0xB7CB5C){std::memcpy(data,&m.step,4);return true;}
 return false;
}
int main(){
 auto defaults=mif::ParseSettings("");Check(!defaults.logCameraSamples);
 auto profile=mif::ParseSettings("[Debug]\nEnabled=1\nLogCameraSamples=1\n");Check(profile.debug&&profile.logCameraSamples&&profile.issues==0);
 auto bad=mif::ParseSettings("[Debug]\nLogCameraSamples=2\n");Check(!bad.logCameraSamples&&bad.invalidValues==1);
 Memory m;mif::CameraState s;Check(mif::ReadCameraState(Read,&m,s)&&s.mode==7&&s.index==1&&s.yaw==1.2f&&s.pitch==-.2f);
 m.fail=true;Check(!mif::ReadCameraState(Read,&m,s));m.fail=false;m.change=true;Check(!mif::ReadCameraState(Read,&m,s));m.change=false;m.fov=NAN;Check(!mif::ReadCameraState(Read,&m,s));
 for(unsigned i=0;i<1025;++i){mif::CameraTrace t;t.consumer=i;t.x=static_cast<LONG>(i);mif::QueueCameraTrace(t);}
 std::array<mif::CameraTrace,1024> traces;Check(mif::DrainCameraTraces(traces.data(),traces.size())==1024);
 for(unsigned i=0;i<1024;++i)Check(traces[i].consumer==i&&traces[i].x==static_cast<LONG>(i));
 Check(mif::DrainCameraTraces(traces.data(),traces.size())==0);
 std::puts("PASS: camera field reads, failure/switch/nonfinite rejection, bounded FIFO and overflow");
}
