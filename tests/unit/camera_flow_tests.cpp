#include "camera_flow_contract.h"
#include <array>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
struct Constants {float x3=-3,y3=3,x25=-2.5f,y4=4,fov=.0125f;};
static bool Read(std::uintptr_t a,float& f,void* ctx)noexcept {
 auto& c=*static_cast<Constants*>(ctx);
 switch(a){case 0x858B50:f=0;return true;case 0x859024:f=c.x3;return true;case 0x858B3C:f=c.y3;return true;
 case 0x8631B0:f=c.x25;return true;case 0x858B90:f=c.y4;return true;case 0x85A5C4:f=c.fov;return true;}
 return false;
}
int main(int argc,char** argv){
 Check(argc==2,"fixture path");std::ifstream input(argv[1],std::ios::binary);
 std::array<unsigned char,5*4096> fixture{};Check(bool(input.read(reinterpret_cast<char*>(fixture.data()),fixture.size())),"assembled fixtures loaded");
 unsigned mutations=0;
 for(unsigned index=0;index<5;++index){
  const auto& r=mif::cameraRoutines[index];std::array<unsigned char,4096> code{};
  std::memcpy(code.data(),fixture.data()+index*4096,4096);Constants constants;mif::CameraOperandPlan p;
  auto analyze=[&](){return mif::AnalyzeCameraOperands(code.data(),code.size(),r.entry,r.verticalOperand-2,0xB6EC1C,0xB6EC18,Read,&constants,p);};
  auto validate=[&](){return mif::ValidateCameraFlow(code.data(),code.size(),r,Read,&constants,p);};
  if(!analyze()||!validate()){std::fprintf(stderr,"routine %s h=%zx v=%zx\n",r.name,p.horizontal,r.verticalOperand);Check(false,"ordered flow must match independently assembled stock math");}
  Check(p.originalCoefficients,"flow certified");
  const auto v=r.verticalOperand-r.entry;
  const std::uint32_t horizontal=0xB6EC1C;
  std::memcpy(code.data()+v,&horizontal,4);Check(analyze()&&p.externalScalar&&validate(),"SilentPatch all-H redirection recognized once");
  const std::uint32_t vertical=0xB6EC18;std::memcpy(code.data()+v,&vertical,4);Check(analyze(),"restore fixture");
  constants.fov=.025f;Check(!validate(),"modified FOV coefficient cannot retain native invariant claim");constants.fov=.0125f;
  if(index==2){
   constants.y3=4;Check(!validate(),"M16 cannot inherit 3:4");constants.y3=3;
   const auto gate=0x510BF8-r.entry;code[gate]=0xEB;
   Check(!validate(),"M16 gate bypass must refuse angular certification");code[gate]=0x7A;
  }
  else {constants.y4=3;Check(!validate(),"external angular fix declines duplicate compensation");constants.y4=4;}
  // Every byte in the contiguous arithmetic span has meaning: a flip must be
  // refused, including stack indices, coefficient pointers and branch targets.
  auto end=v+10;if(index==1)end=v+12;if(index==2)end=v+25;if(index==4)end=v+65;
  for(std::size_t i=r.flow-r.entry;i<end;++i){
   code[i]^=1;Check(!validate(),"semantic byte mutation must not claim normalization");code[i]^=1;++mutations;
  }
  code[v-2]=0x90;Check(!analyze(),"truncated/foreign target rejected");
  std::printf("PASS: %s ordered flow, scalar ownership, coefficients, mutations\n",r.name);
 }
 std::printf("PASS: %u arithmetic/flow mutations rejected\n",mutations);
}
