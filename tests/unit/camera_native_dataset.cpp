#include "camera_flow_contract.h"
#include "patch_transaction.h"
#include <array>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdio>
struct Memory {std::array<unsigned char,4096> code;std::uintptr_t entry;};
static bool ReadFloat(std::uintptr_t a,float& f,void*)noexcept {
 switch(a){case 0x858B50:f=0;return true;case 0x859024:f=-3;return true;case 0x858B3C:f=3;return true;case 0x8631B0:f=-2.5f;return true;case 0x858B90:f=4;return true;case 0x85A5C4:f=.0125f;return true;}return false;
}
static bool Read(void* p,const mif::PatchWord& w,std::uint32_t& v,std::uint16_t& op){auto& m=*static_cast<Memory*>(p);auto at=w.address-m.entry;std::memcpy(&op,m.code.data()+at-2,2);std::memcpy(&v,m.code.data()+at,4);return true;}
static bool Protect(void*,std::uintptr_t,bool,std::uint32_t& p){p=0x20;return true;}
static bool Write(void* p,std::uintptr_t address,std::uint32_t v){auto& m=*static_cast<Memory*>(p);std::memcpy(m.code.data()+address-m.entry,&v,4);return true;}
static bool Flush(void*){return true;}
struct Case {std::uint32_t routine;float dx,dy,fov,expectedYaw,expectedPitch,x,y;};
int main(int argc,char** argv){
 if(argc!=3)return 2;
 std::ifstream input(argv[1],std::ios::binary);std::ofstream out(argv[2],std::ios::binary);
 const std::uint32_t header[]={0x5846494D,1000};out.write(reinterpret_cast<const char*>(header),sizeof(header));
 for(const auto& r:mif::cameraRoutines){
  Memory m;m.entry=r.entry;if(!input.read(reinterpret_cast<char*>(m.code.data()),4096))return 3;
  mif::CameraOperandPlan plan;
  if(!mif::AnalyzeCameraOperands(m.code.data(),4096,r.entry,r.verticalOperand-2,0xB6EC1C,0xB6EC18,ReadFloat,nullptr,plan)||
     !mif::ValidateCameraFlow(m.code.data(),4096,r,ReadFloat,nullptr,plan))return 4;
  const mif::PatchWord words[]={{plan.horizontal,0xB6EC1C,0xB6ED00,plan.horizontalOpcode},{r.verticalOperand,0xB6EC18,0xB6ED04,plan.verticalOpcode}};
  const mif::PatchMemory api{&m,Read,Protect,Write,Flush};
  if(!mif::CommitPatchWords(words,2,false,api).Complete())return 5;
  out.write(reinterpret_cast<const char*>(m.code.data()),4096);
  if(!mif::CommitPatchWords(words,2,true,api).Complete())return 6;
 }
 unsigned cases=0;
 for(unsigned index=0;index<5;++index)for(bool fix:{false,true})for(bool linked:{false,true})
  for(float fov:{3.f,15.f,30.f,70.f,120.f})for(float dx:{-12000.f,-1.f,0.f,1.f,12345.f})for(float sign:{-1.f,1.f}){
   mif::Settings s;s.fixAxisImbalance=fix;s.linkAxes=linked;s.sensitivityX=.5;s.sensitivityY=2;
   mif::SensitivityTargets t;const auto path=mif::cameraRoutines[index].path;const auto gain=mif::CameraCoefficients(path);
   if(!mif::CalculateCameraSensitivity(s,.0025,.0015,false,path,t))return 7;
   Case c{index,dx,dx*sign,fov,0,0,static_cast<float>(t.x),static_cast<float>(t.y)};
   c.expectedYaw=static_cast<float>(-gain.x*c.dx*c.x*c.fov*.0125f);c.expectedPitch=static_cast<float>(gain.y*c.dy*c.y*c.fov*.0125f);
   out.write(reinterpret_cast<const char*>(&c),sizeof(c));++cases;
  }
 if(!out||cases!=header[1])return 8;
 std::printf("PASS: %u x87 fixture cases generated through production planner, cell targets, transactional apply/restore\n",cases);
}
