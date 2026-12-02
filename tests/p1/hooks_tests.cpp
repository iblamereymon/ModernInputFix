#include "hooks.h"
#include "logger.h"
#include "MinHook.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
static unsigned creates=0,enables=0,removes=0,freezeCode=0;
static bool nullOriginal=false;
static MH_STATUS createResult=MH_OK,enableResult=MH_OK,removeResult=MH_OK;
static mif::HookSlot* current=nullptr;
namespace mif {void Record(Event e,unsigned code) noexcept {if(e==Event::FreezeUnavailable)freezeCode=code;}}
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID,LPVOID,LPVOID* out){++creates;*out=nullOriginal?nullptr:reinterpret_cast<void*>(3);return createResult;}
extern "C" MH_STATUS WINAPI MH_EnableHook(LPVOID){++enables;check(current->trampoline.load()==reinterpret_cast<void*>(3),"trampoline before enable");return enableResult;}
extern "C" MH_STATUS WINAPI MH_RemoveHook(LPVOID){++removes;return removeResult;}
static bool install(mif::HookSlot& s){current=&s;return mif::InstallHook(s,reinterpret_cast<void*>(1),reinterpret_cast<void*>(2));}
int main(){
 {mif::HookSlot s;fake::mutexFailure=true;check(!install(s)&&creates==0&&enables==0,"no hooks without mutex");fake::mutexFailure=false;
 fake::waitResult=258;check(!install(s)&&creates==0&&enables==0&&freezeCode==258,"timeout prevents hooks and records reason");fake::waitResult=0;
 createResult=MH_ERROR_ALREADY_CREATED;check(!install(s)&&removes==0,"never remove unknown hook");
 createResult=MH_OK;enableResult=MH_ERROR_MEMORY_PROTECT;check(!install(s)&&s.state.load()==mif::HookState::Created&&removes==0&&s.trampoline.load(),"failed activation retains possibly executing trampoline");
 const auto before=creates;enableResult=MH_OK;check(install(s)&&creates==before,"retry owned entry without recreation");check(install(s)&&creates==before,"install once");
 check(!mif::InstallHook(s,reinterpret_cast<void*>(9),reinterpret_cast<void*>(2)),"target mismatch");}
 {mif::HookSlot s;nullOriginal=true;removeResult=MH_ERROR_MEMORY_ALLOC;
 check(!install(s)&&s.state.load()==mif::HookState::Created&&!s.trampoline.load(),"failed pre-enable cleanup retains invalid disabled entry");const auto count=enables;
 check(!install(s)&&enables==count,"never enable null trampoline on retry");}
 {mif::HookSlot s;current=&s;nullOriginal=false;removeResult=MH_OK;const auto before=creates;
 std::atomic<unsigned> successes{0};std::vector<std::thread> callers;
 for(int i=0;i<8;++i)callers.emplace_back([&]{if(mif::InstallHook(s,reinterpret_cast<void*>(1),reinterpret_cast<void*>(2)))++successes;});
 for(auto& t:callers) t.join();
 check(successes==8&&creates==before+1,"eight concurrent installs create once");}
 std::puts("PASS: hook ownership, retention, coordination and concurrent callers");
}
