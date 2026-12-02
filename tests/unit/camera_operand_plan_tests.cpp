#include "camera_operand_plan.h"
#include <array>
#include <cstring>
#include <cstdio>
#include <cstdlib>
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
static bool ReadFloat(std::uintptr_t p,float& v,void*)noexcept {if(p==0x3000)v=3;else if(p==0x4000)v=4;else return false;return true;}
static void Instruction(unsigned char* p,unsigned a,std::uint32_t ref){p[0]=0xD9;p[1]=static_cast<unsigned char>(a);std::memcpy(p+2,&ref,4);}
int main(){
 std::array<unsigned char,256> code{};code.fill(0x90);
 Instruction(code.data()+8,5,0x3000);Instruction(code.data()+16,5,0x4000);
 Instruction(code.data()+80,5,0xB6EC1C);Instruction(code.data()+96,5,0xB6EC18);
 mif::CameraOperandPlan p;
 auto analyze=[&](){return mif::AnalyzeCameraOperands(code.data(),code.size(),0x1000,0x1060,0xB6EC1C,0xB6EC18,ReadFloat,nullptr,p);};
 Check(analyze()&&p.horizontal==0x1052&&!p.externalScalar&&!p.originalCoefficients,"unrelated constants must not certify angular flow");
 Instruction(code.data()+96,5,0xB6EC1C);Check(analyze()&&p.externalScalar,"external scalar redirection recognized");
 Instruction(code.data()+96,5,0x12345678);Check(!analyze(),"foreign scalar operand rejected");
 Instruction(code.data()+96,5,0xB6EC18);Instruction(code.data()+64,5,0xB6EC1C);Check(!analyze(),"ambiguous horizontal candidate rejected");
 for(unsigned i=64;i<70;++i)code[i]=0x90;
 code[0]=0xE9;Check(!analyze(),"detoured entry rejected");code[0]=0x90;
 for(unsigned i=80;i<86;++i)code[i]=0x90;
 Instruction(code.data()+112,5,0xB6EC1C);
 Check(analyze()&&p.horizontal==0x1072,"AimWeapon reads horizontal AFTER vertical");
 for(unsigned i=112;i<118;++i)code[i]=0x90;
 Instruction(code.data()+80,5,0xB6EC1C);
 Instruction(code.data()+16,5,0x9999);Check(analyze()&&!p.originalCoefficients,"unknown coefficient block cannot claim angular normalization");
 Check(!mif::AnalyzeCameraOperands(code.data(),97,0x1000,0x1060,0xB6EC1C,0xB6EC18,ReadFloat,nullptr,p),"truncated target rejected");
 // B8 imm32 followed by NOP: embedded D9 05 is not an instruction boundary.
 for(unsigned i=80;i<86;++i)code[i]=0x90;
 code[78]=0xB8;code[79]=0xD9;code[80]=0x05;code[81]=0x1C;code[82]=0xEC;
 Check(!analyze(),"scalar-looking immediate cannot become a patch point");
 std::puts("PASS: actual HDE32 local operand planning, coefficients, external scalar, foreign/mixed/ambiguous/truncated/misaligned rejection");
}
