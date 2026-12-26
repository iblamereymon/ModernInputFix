// Exercise the entry body as an ordinary function. The host Win32 double
// intentionally omits WINAPI; MSVC reserves DllMain for the real DLL ABI.
#include <windows.h>
constexpr DWORD MEM_COMMIT=0x1000, MEM_IMAGE=0x1000000;
constexpr DWORD PAGE_EXECUTE=0x10, PAGE_EXECUTE_READ=0x20, PAGE_EXECUTE_READWRITE=0x40,
                PAGE_EXECUTE_WRITECOPY=0x80, PAGE_GUARD=0x100;
struct MEMORY_BASIC_INFORMATION {
    LPVOID AllocationBase;
    DWORD State, Type, Protect;
};
static const void* unverifiedTarget=nullptr;
static const void* exportedTarget=nullptr;
static unsigned factoryImageRefs=0, factoryImageLookups=0;
static thread_local bool createGuardHeld=false;
static bool factoryLoaderUnderGuard=false;
static HMODULE ImageForAddress(const void* address) {
    return reinterpret_cast<HMODULE>(address==exportedTarget?55:91);
}
inline std::size_t TestVirtualQuery(const void* address, MEMORY_BASIC_INFORMATION* memory, std::size_t size) {
    if (address==unverifiedTarget) return 0;
    *memory={ImageForAddress(address),MEM_COMMIT,MEM_IMAGE,PAGE_EXECUTE_READ};
    return size;
}
inline BOOL TestGetModuleHandleExW(DWORD flags, LPCWSTR address, HMODULE* module) {
    if (flags&GET_MODULE_HANDLE_EX_FLAG_PIN) return GetModuleHandleExW(flags,address,module);
    *module=ImageForAddress(address);
    if (static_cast<const void*>(address)!=exportedTarget) {
        ++factoryImageRefs; ++factoryImageLookups;
        if(createGuardHeld) factoryLoaderUnderGuard=true;
    }
    return TRUE;
}
inline BOOL TestFreeLibrary(HMODULE module) {
    if (module==reinterpret_cast<HMODULE>(91)) {
        --factoryImageRefs;
        if(createGuardHeld) factoryLoaderUnderGuard=true;
    }
    return FreeLibrary(module);
}
#define VirtualQuery TestVirtualQuery
#define GetModuleHandleExW TestGetModuleHandleExW
#define FreeLibrary TestFreeLibrary
#define DllMain TestDllMain
#include "../../src/HighPollingRateFix.cpp"
#undef DllMain
#undef FreeLibrary
#undef GetModuleHandleExW
#undef VirtualQuery
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
static unsigned creates=0,enables=0,removes=0;
static MH_STATUS createStatus=MH_OK,enableStatus=MH_OK;
namespace mif {bool StartDiagnostics(const wchar_t*,const Settings&) noexcept {return true;}}
static unsigned rawStarts=0;
namespace rawmouse {bool Start(){++rawStarts;return false;}}

namespace {
constexpr auto kNativeDevice=77;
HRESULT nativeCreateResult=S_OK;
bool returnNullDevice=false;
struct Factory : IUnknown {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, LPVOID* result) override {
        Factory* alias = IsEqualIID(iid, IID_IDirectInput8A) ? ansi :
                         IsEqualIID(iid, IID_IDirectInput8W) ? wide : nullptr;
        *result=alias;
        if (!alias) return E_NOINTERFACE;
        alias->AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override { return --references; }
    virtual HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID, LPDIRECTINPUTDEVICE8A* out, LPUNKNOWN) {
        *out=returnNullDevice || FAILED(nativeCreateResult) ? nullptr : reinterpret_cast<LPDIRECTINPUTDEVICE8A>(kNativeDevice);
        return nativeCreateResult;
    }
    Factory* ansi=nullptr;
    Factory* wide=nullptr;
    ULONG references=1;
};
struct WideFactory : Factory {
    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID guid, LPDIRECTINPUTDEVICE8A* out, LPUNKNOWN outer) override {
        return Factory::CreateDevice(guid, out, outer);
    }
};
Factory ansiFactory, sharedFactory;
WideFactory wideFactory;
// This host header deliberately does not model COM __stdcall. On MSVC x86
// its C++ virtual methods use thiscall, so their addresses cannot be invoked
// as free-function trampolines. The fake hook owns this typed boundary; the
// loaded-ASI smoke separately exercises the actual SDK/MinHook ABI.
HRESULT STDMETHODCALLTYPE NativeCreateAdapter(void* self,REFGUID guid,void* out,LPUNKNOWN outer) {
    return static_cast<Factory*>(self)->CreateDevice(guid,static_cast<LPDIRECTINPUTDEVICE8A*>(out),outer);
}
struct Hook { LPVOID target; LPVOID detour; bool enabled=false; };
std::vector<Hook> hooks;

HRESULT CallCreate(Factory* factory, LPDIRECTINPUTDEVICE8A* out) {
    const auto* target=VtableEntry(factory, kVtableCreateDevice);
    for (const auto& hook:hooks)
        if (hook.target==target && hook.enabled) {
            using Call=HRESULT(STDMETHODCALLTYPE*)(Factory*,REFGUID,LPDIRECTINPUTDEVICE8A*,LPUNKNOWN);
            return reinterpret_cast<Call>(hook.detour)(factory, GUID_SysMouse, out, nullptr);
        }
    return factory->CreateDevice(GUID_SysMouse, out, nullptr);
}
}

static HRESULT WINAPI FakeExport(HINSTANCE,DWORD,REFIID iid,LPVOID* out,LPUNKNOWN){return ansiFactory.QueryInterface(iid,out);}
extern "C" MH_STATUS WINAPI MH_Initialize(){return MH_OK;}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original){
    ++creates;
    if (createStatus!=MH_OK) return createStatus;
    for (const auto& hook:hooks)
        if (hook.target==target) return MH_ERROR_ALREADY_CREATED;
    *original=target==exportedTarget?target:reinterpret_cast<void*>(&NativeCreateAdapter);
    hooks.push_back({target,detour});
    return MH_OK;
}
extern "C" MH_STATUS WINAPI MH_EnableHook(LPVOID target){
    ++enables;
    if (enableStatus!=MH_OK) return enableStatus;
    for (auto& hook:hooks)
        if (hook.target==target) hook.enabled=true;
    return MH_OK;
}
extern "C" MH_STATUS WINAPI MH_RemoveHook(LPVOID){++removes;return MH_OK;}
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
int main(int argc,char** argv){if(argc!=2)return 2;const char* t=argv[1];fake::exportFunction=reinterpret_cast<FARPROC>(&FakeExport);
 exportedTarget=reinterpret_cast<const void*>(&FakeExport);
 const bool sharedAnsiFirst=std::strcmp(t,"shared_target_ansi_first")==0;
 const bool sharedWideFirst=std::strcmp(t,"shared_target_wide_first")==0;
 const bool sameReceiver=std::strcmp(t,"same_factory_identity")==0;
 const bool shared=sharedAnsiFirst||sharedWideFirst||sameReceiver;
 Factory* wide=sameReceiver?&ansiFactory:shared?&sharedFactory:&wideFactory;
 ansiFactory.ansi=&ansiFactory;ansiFactory.wide=wide;
 wide->ansi=&ansiFactory;wide->wide=wide;
 if(std::strcmp(t,"pin_failure")==0){fake::pinFailure=true;TestDllMain(reinterpret_cast<HINSTANCE>(1),DLL_PROCESS_ATTACH,nullptr);check(mif::GetInitializationState()==mif::InitState::Fallback&&fake::createThreadCalls==0,"pin failure prevents startup");}
 else if(std::strcmp(t,"bootstrap_thread_failure")==0){fake::threadFailure=true;TestDllMain(reinterpret_cast<HINSTANCE>(1),DLL_PROCESS_ATTACH,nullptr);check(mif::GetInitializationState()==mif::InitState::Fallback&&creates==0&&fake::beginThreadCalls==1,"CRT thread failure fallback");}
 else {
  if(std::strcmp(t,"disabled")==0){fake::fileExists=true;fake::fileData="[General]\nEnabled=0\n";fake::fileLength=20;}
  else if(!std::strcmp(t,"raw_failure_camera")||!std::strcmp(t,"shared_target_other_receiver")||!std::strcmp(t,"aggregated_native_mouse")){fake::fileExists=true;fake::fileData="[Sensitivity]\nEnabled=1\n";fake::fileLength=static_cast<DWORD>(std::strlen(fake::fileData));}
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
  else if(std::strcmp(t,"late_creation_failure")==0||std::strcmp(t,"raw_failure_preserves_real_device")==0||!std::strcmp(t,"raw_failure_camera")){
   check(mif::GetInitializationState()==mif::InitState::Ready,"export ready");if(std::strcmp(t,"late_creation_failure")==0)createStatus=MH_ERROR_UNSUPPORTED_FUNCTION;
   LPVOID input=nullptr;check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&input==&ansiFactory,"real DI object preserved");LPDIRECTINPUTDEVICE8A device=nullptr;
   if(std::strcmp(t,"late_creation_failure")==0)check(g_createHookA.state.load()!=mif::HookState::Enabled,"failed lazy hook remains fallback");
   else check(CallCreate(static_cast<Factory*>(input),&device)==S_OK&&device==reinterpret_cast<LPDIRECTINPUTDEVICE8A>(kNativeDevice)&&rawStarts==1,"failed RawStart preserves original mouse");
   if(!std::strcmp(t,"raw_failure_camera"))check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,"unwrapped native mouse after Raw startup failure suspends the camera");
  }else if(std::strcmp(t,"unverified_factory_image")==0||std::strcmp(t,"retained_factory_image")==0){
   const bool verify=std::strcmp(t,"retained_factory_image")==0;
   fake::afterSrwLock=[](SRWLOCK* p){if(p==&g_createHookLock)createGuardHeld=true;};
   fake::beforeSrwRelease=[](SRWLOCK* p){if(p==&g_createHookLock)createGuardHeld=false;};
   if(verify)enableStatus=MH_ERROR_MEMORY_PROTECT;
   else unverifiedTarget=VtableEntry(&ansiFactory,kVtableCreateDevice);
   LPVOID input=nullptr;
   check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&input==&ansiFactory,
         "factory hook decisions preserve the original COM result");
   check(creates==(verify?2u:1u),"factory target must be in a verified executable image before patching");
   check(factoryImageRefs==(verify?1u:0u),"possible trampoline readers retain the target's own module reference");
   check(!factoryLoaderUnderGuard,"do not hold the factory lock while acquiring or releasing a loader reference");
   if(verify) {
    enableStatus=MH_OK;
    check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&
          g_createHookA.state.load()==mif::HookState::Enabled&&creates==2u,
          "retry reuses the previously retained trampoline");
    check(factoryImageRefs==1u&&!factoryLoaderUnderGuard,"retry retains exactly one image without loader lock inversion");
    check(factoryImageLookups==1u,"retry of a valid retained trampoline needs no second loader lookup");
   }
  }else if(std::strcmp(t,"aggregated_native_mouse")==0){
   LPVOID input=nullptr;
   check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&
         g_createHookA.state.load()==mif::HookState::Enabled,"hook a classifiable ANSI factory");
   LPDIRECTINPUTDEVICE8A output=nullptr;
   const GUID nonMouse{};
   const auto refs=ansiFactory.references;
   check(HookedCreateDeviceA(&ansiFactory,nonMouse,&output,&ansiFactory)==S_OK&&
         mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"unrelated aggregates keep camera state");
   nativeCreateResult=DIERR_INPUTLOST;
   check(HookedCreateDeviceA(&ansiFactory,GUID_SysMouse,&output,&ansiFactory)==DIERR_INPUTLOST&&
         mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"a failed aggregate creates no native mouse");
   nativeCreateResult=S_OK;
   check(HookedCreateDeviceA(&ansiFactory,GUID_SysMouse,&output,&ansiFactory)==S_OK&&
         output==reinterpret_cast<LPDIRECTINPUTDEVICE8A>(kNativeDevice)&&!rawStarts&&ansiFactory.references==refs,
         "an aggregated system mouse and the controlling unknown are never wrapped or retained");
   check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,
         "a successfully returned aggregated native mouse retires the camera");
  }else if(std::strcmp(t,"shared_target_other_receiver")==0){
   LPVOID input=nullptr;
   check(HookedDirectInput8Create(nullptr,0,IID_IDirectInput8A,&input,nullptr)==S_OK&&
         g_createHookA.state.load()==mif::HookState::Enabled,"unambiguous ANSI factory permits an ANSI hook");
   sharedFactory.ansi=&ansiFactory;
   sharedFactory.wide=&sharedFactory;
   LPDIRECTINPUTDEVICE8A device=nullptr;
   check(mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"test configured camera");
   const GUID nonMouse{};
   check(HookedCreateDeviceA(&sharedFactory,nonMouse,&device,nullptr)==S_OK&&
         mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"unrelated device preserves camera state");
   nativeCreateResult=DIERR_INPUTLOST;
   check(CallCreate(&sharedFactory,&device)==DIERR_INPUTLOST&&
         mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"failed creation cannot hand over a mouse");
   nativeCreateResult=S_OK;returnNullDevice=true;
   check(CallCreate(&sharedFactory,&device)==S_OK&&!device&&
         mif::CurrentSensitivityState()==mif::SensitivityState::Pending,"empty output does not disable camera");
   returnNullDevice=false;
   check(CallCreate(&sharedFactory,&device)==S_OK&&device==reinterpret_cast<LPDIRECTINPUTDEVICE8A>(kNativeDevice)&&
         rawStarts==0,"an unexpected receiver of the same target keeps its native device");
   check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,
         "an observed native system mouse escaping on a shared entry retires camera ownership");
  }else if(shared){
   LPVOID first=nullptr,second=nullptr;
   check(VtableEntry(&ansiFactory,kVtableCreateDevice)==VtableEntry(wide,kVtableCreateDevice),"fixture has one common native CreateDevice target");
   check(HookedDirectInput8Create(nullptr,0,sharedWideFirst?IID_IDirectInput8W:IID_IDirectInput8A,&first,nullptr)==S_OK&&
         HookedDirectInput8Create(nullptr,0,sharedWideFirst?IID_IDirectInput8A:IID_IDirectInput8W,&second,nullptr)==S_OK,"both native factories are available");
   LPDIRECTINPUTDEVICE8A ansiDevice=nullptr,wideDevice=nullptr;
   check(CallCreate(static_cast<Factory*>(first),&ansiDevice)==S_OK&&CallCreate(static_cast<Factory*>(second),&wideDevice)==S_OK&&
         ansiDevice==reinterpret_cast<LPDIRECTINPUTDEVICE8A>(kNativeDevice)&&wideDevice==ansiDevice,
         "both native results survive a shared target");
   check(rawStarts==0,"a shared target cannot start Raw wrapping under either factory identity");
   check(ansiFactory.references==(sameReceiver?3u:2u)&&wide->references==(sameReceiver?3u:2u),
         "alias checks preserve the caller's native factory references");
  }else return 2;
 }
 std::printf("PASS: bootstrap %s\n",t);return 0;
}
