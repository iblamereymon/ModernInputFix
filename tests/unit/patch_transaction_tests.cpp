#include "patch_transaction.h"
#include <array>
#include <cstdio>
struct Memory {std::array<std::uint32_t,3> value{{10,20,30}};int writes=0,prepares=0,restores=0,flushes=0;int failWrite=-1,failPrepare=-1,failRestore=-1,failFlush=-1;};
static bool Read(void* p,const mif::PatchWord& w,std::uint32_t& v,std::uint16_t& o){v=static_cast<Memory*>(p)->value[w.address];o=0x05d9;return true;}
static bool Protect(void* p,std::uintptr_t,bool enable,std::uint32_t& old){auto& m=*static_cast<Memory*>(p);if(enable){old=0x20;return m.prepares++!=m.failPrepare;}return m.restores++!=m.failRestore;}
static bool Write(void* p,std::uintptr_t a,std::uint32_t v){auto& m=*static_cast<Memory*>(p);m.value[a]=v;return m.writes++!=m.failWrite;}
static bool Flush(void* p){auto& m=*static_cast<Memory*>(p);return m.flushes++!=m.failFlush;}
int main(){const mif::PatchWord words[]={{0,10,100,0x05d9},{1,20,200,0x05d9},{2,30,300,0x05d9}};
 for(int test=0;test<7;++test){Memory m;
  if(test==1)m.failRestore=1;
  if(test==2)m.failPrepare=1;
  if(test==3)m.failWrite=1;
  if(test==4)m.failFlush=0;
  if(test==5)m.value[1]=999;
  if(test==6)m.value={{100,999,300}};
  const auto r=mif::CommitPatchWords(words,3,test==6,{&m,Read,Protect,Write,Flush});bool ok=true;
  if(test==0)ok=r.Complete()&&m.value[2]==300;
  if(test==1)ok=!r.Complete()&&!r.protectionRestored;
  if(test==2)ok=!r.committed&&m.writes==0&&m.restores==1;
  if(test==3||test==4)ok=!r.committed&&r.rollbackComplete&&m.value==std::array<std::uint32_t,3>{{10,20,30}};
  if(test==5)ok=r.conflict&&m.writes==0;
  if(test==6)ok=r.conflict&&!r.Complete()&&m.value==std::array<std::uint32_t,3>{{10,999,30}};
  if(!ok){std::fprintf(stderr,"FAIL: patch transaction %d\n",test);return 1;}
 }
 std::puts("PASS: seven patch transaction fault/ownership/rollback cases (memory boundary, not GTA)");
}
