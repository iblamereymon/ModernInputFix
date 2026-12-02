// Exercise the entry body as an ordinary function. The host Win32 double
// intentionally omits WINAPI; MSVC reserves DllMain for the real DLL ABI.
#define DllMain TestDllMain
#include "../../src/HighPollingRateFix.cpp"
#undef DllMain
#include <cstdio>
#include <cstdlib>
#include <cstring>
static unsigned creates=0,enables=0,removes=0;
static MH_STATUS createStatus=MH_OK,enableStatus=MH_OK;
namespace mif {bool StartDiagnostics(const wchar_t*,bool,bool) noexcept {return true;}}
namespace rawmouse {bool Start(){return false;}}
static HRESULT STDMETHODCALLTYPE FakeCreate(IDirectInput8A*,REFGUID,LPDIRECTINPUTDEVICE8A* out,LPUNKNOWN){*out=reinterpret_cast<LPDIRECTINPUTDEVICE8A>(77);return S_OK;}
static void* table[4]={nullptr,nullptr,nullptr,reinterpret_cast<void*>(&FakeCreate)};static void** object=table;
static HRESULT WINAPI FakeExport(HINSTANCE,DWORD,REFIID,LPVOID* out,LPUNKNOWN){*out=&object;return S_OK;}
extern "C" MH_STATUS WINAPI MH_Initialize(){return MH_OK;}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID,LPVOID* original){++creates;*original=target==reinterpret_cast<void*>(&FakeExport)?reinterpret_cast<void*>(&FakeExport):reinterpret_cast<void*>(&FakeCreate);return createStatus;}
extern "C" MH_STATUS WINAPI MH_EnableHook(LPVOID){++enables;return enableStatus;}
extern "C" MH_STATUS WINAPI MH_RemoveHook(LPVOID){++removes;return MH_OK;}
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
int main(int argc,char** argv){if(argc!=2)return 2;const char* t=argv[1];fake::exportFunction=reinterpret_cast<FARPROC>(&FakeExport);
 if(std::strcmp(t,"pin_failure")==0){fake::pinFailure=true;TestDllMain(reinterpret_cast<HINSTANCE>(1),DLL_PROCESS_ATTACH,nullptr);check(mif::GetInitializationState()==mif::InitState::Fallback&&fake::createThreadCalls==0,"pin failure prevents startup");}
 else if(std::strcmp(t,"bootstrap_thread_failure")==0){fake::threadFailure=true;TestDllMain(reinterpret_cast<HINSTANCE>(1),DLL_PROCESS_ATTACH,nullptr);check(mif::GetInitializationState()==mif::InitState::Fallback&&creates==0&&fake::beginThreadCalls==1,"CRT thread failure fallback");}
 else {
  if(std::strcmp(t,"disabled")==0){fake::fileExists=true;fake::fileData="[General]\nEnabled=0\n";fake::fileLength=20;}
  else if(std::strcmp(t,"load_failure")==0)fake::loadFailure=true;
  else if(std::strcmp(t,"export_failure")==0)fake::exportFailure=true;
  else if(std::strcmp(t,"enable_failure")==0)enableStatus=MH_ERROR_MEMORY_PROTECT;
  else if(std::strcmp(t,"freeze_timeout")==0)fake::waitResult=258;
  Initialize(reinterpret_cast<HMODULE>(1));
  if(std::strcmp(t,"disabled")==0)check(fake::loadCalls==0&&creates==0&&mif::GetInitializationState()==mif::InitState::Fallback,"disabled keeps real DirectInput");
  else if(std::strcmp(t,"load_failure")==0)check(creates==0&&mif::GetInitializationState()==mif::InitState::Fallback,"DLL failure");
  else if(std::strcmp(t,"export_failure")==0)check(creates==0&&fake::freeCalls==1&&mif::GetInitializationState()==mif::InitState::Fallback,"export failure releases reference");
  else if(std::strcmp(t,"enable_failure")==0)check(removes==0&&fake::freeCalls==0&&g_exportHook.trampoline.load()!=nullptr&&mif::GetInitializationState()==mif::InitState::Fallback,"enable failure retains trampoline/module");
  else if(std::strcmp(t,"freeze_timeout")==0)check(creates==0&&enables==0&&mif::GetInitializationState()==mif::InitState::Fallback,"no patch after timeout");
  else if(std::strcmp(t,"late_creation_failure")==0||std::strcmp(t,"raw_failure_preserves_real_device")==0){
   check(mif::GetInitializationState()==mif::InitState::Ready,"export ready");if(std::strcmp(t,"late_creation_failure")==0)createStatus=MH_ERROR_UNSUPPORTED_FUNCTION;
   LPVOID input=nullptr;check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&input==&object,"real DI object preserved");LPDIRECTINPUTDEVICE8A device=nullptr;
   if(std::strcmp(t,"late_creation_failure")==0)check(g_createHookA.state.load()!=mif::HookState::Enabled,"failed lazy hook remains fallback");
   else check(HookedCreateDeviceA(reinterpret_cast<IDirectInput8A*>(input),GUID_SysMouse,&device,nullptr)==S_OK&&device==reinterpret_cast<LPDIRECTINPUTDEVICE8A>(77),"failed RawStart preserves original mouse");
  }else return 2;
 }
 std::printf("PASS: bootstrap %s\n",t);return 0;
}
