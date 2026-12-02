/* Native Linux IA32 fixture runner, NOT Windows/GTA validation. No libc.
   Executes only independently assembled mouse arithmetic after the production
   HDE planner has redirected its scalar operands. Never installs game hooks. */
typedef unsigned u32;
typedef unsigned char u8;
struct Case {u32 routine;float dx,dy,fov,expectedYaw,expectedPitch,x,y;};
static u8 fixtures[5*4096];
extern void RunFlow(void* entry,u32 routine);
extern void ResumeFlow(void);
static int syscall3(int number,int a,int b,int c){int result;__asm__ volatile("int $0x80":"=a"(result):"a"(number),"b"(a),"c"(b),"d"(c):"memory");return result;}
static int ReadAll(int file,void* data,u32 size){u8* p=data;while(size){int n=syscall3(3,file,(int)p,(int)size);if(n<=0)return 0;p+=n;size-=(u32)n;}return 1;}
static void Map(u32 address,u32 length){
 int result;
 __asm__ volatile("push %%ebp; xor %%ebp,%%ebp; int $0x80; pop %%ebp":"=a"(result):"a"(192),"b"(address),"c"(length),"d"(7),"S"(0x32),"D"(-1):"memory");
 if((u32)result!=address)syscall3(1,3,0,0);
}
static void Copy(u8* to,const u8* from,u32 n){while(n--)*to++=*from++;}
static void Jump(u32 site,u32 destination){*(u8*)site=0xE9;*(u32*)(site+1)=destination-(site+5);}
static float Abs(float f){return f<0?-f:f;}
static int Finite(float f){union {float f;u32 bits;} v;v.f=f;return ((v.bits>>23)&255)!=255;}
int Main(int argc,char** argv){
 const u32 entries[]={0x50EB70,0x50F970,0x5105C0,0x511B50,0x521500};
 const u32 flows[]={0x50F012,0x50FAF6,0x510C0E,0x511DD4,0x52225D};
 const u32 joins[]={0x50EFD2,0x50FBB2,0x510D62,0x511D94,0x5225E3};
 u32 header[2],i,n;struct Case c;
 if(argc!=2)return 2;
 int file=syscall3(5,(int)argv[1],0,0);
 if(file<0 || !ReadAll(file,header,8) || header[0]!=0x5846494D || header[1]>10000 ||
    !ReadAll(file,fixtures,sizeof(fixtures)))return 4;
 Map(0x500000,0x30000);Map(0x850000,0x20000);Map(0xB60000,0x20000);Map(0xC00000,0x10000);
 *(float*)0x859024=-3;*(float*)0x858B90=4;*(float*)0x8631B0=-2.5f;*(float*)0x858B3C=3;*(float*)0x85A5C4=.0125f;
 for(n=0;n<header[1];++n){
  if(!ReadAll(file,&c,sizeof(c)) || c.routine>=5)return 5;
  i=c.routine;
  Copy((u8*)entries[i],fixtures+4096*i,4096);
  for(u32 j=0;j<0x238;++j)((u8*)0xC02000)[j]=0;
  for(u32 j=0;j<256;++j)((u8*)0xC00F00)[j]=0;
  *(float*)0xB6ED00=c.x;*(float*)0xB6ED04=c.y;
  *(float*)0xB73424=c.dx;*(float*)0xB73428=c.dy;
  *(float*)0xC020B4=c.fov;
  /* RunFlow's call pushes a return word at C00FFC. Aim retains a GetPad
     argument at entry then adds ESP by four; exit uses ResumeFlow directly. */
  u8* stack=(u8*)0xC00FFC;
  if(i==0){*(float*)(stack+0x18)=c.dx;*(float*)(stack+0x1C)=c.dy;}
  if(i==1){*(float*)(stack+0x1C)=c.dx;*(float*)(stack+0x20)=c.dy;}
  if(i==2){*(float*)0xC00004=-3*c.dx;*(float*)(stack+0x20)=3*c.dy;}
  if(i==3){*(float*)(stack+0x1C)=c.dx;*(float*)(stack+0x20)=c.dy;}
  if(i==1){((u8*)joins[i])[0]=0xDD;((u8*)joins[i])[1]=0xD8;Jump(joins[i]+2,(u32)&ResumeFlow);}
  else if(i==4)Jump(joins[i],(u32)&ResumeFlow);
  else Jump(joins[i]+28,(u32)&ResumeFlow);
  RunFlow((void*)flows[i],i);
  float yaw=*(float*)0xC020BC,pitch=*(float*)0xC020AC;
  if(i==1){yaw=*(float*)(stack+0x14);pitch=*(float*)(stack+0x10);}
  if(!Finite(yaw)||!Finite(pitch)||Abs(yaw-c.expectedYaw)>1e-6f*(1+Abs(c.expectedYaw)) ||
     Abs(pitch-c.expectedPitch)>1e-6f*(1+Abs(c.expectedPitch)))return 6;
 }
 const char pass[]="PASS: x86/x87 fixture instructions and production-planned operands; NOT Windows/GTA\n";
 syscall3(4,1,(int)pass,sizeof(pass)-1);return 0;
}
