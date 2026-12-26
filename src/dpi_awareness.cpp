#include "dpi_awareness.h"
#include "config.h"
#include "logger.h"
#include <cstring>
#include <atomic>
namespace mif {
namespace {
DpiApi api;
std::atomic<DpiMode> mode{DpiMode::Unavailable};
template <class T> T Resolve(HMODULE module, const char *name) {
    T result = nullptr;
    const FARPROC address = module ? GetProcAddress(module, name) : nullptr;
    static_assert(sizeof(result) == sizeof(address));
    std::memcpy(&result, &address, sizeof(result));
    return result;
}
BOOL CALLBACK FindWindow(HWND window, LPARAM value) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == GetCurrentProcessId())
        *reinterpret_cast<bool *>(value) = true;
    return TRUE;
}
} // namespace
const DpiApi &SystemDpiApi() noexcept { return api; }
DpiMode EffectiveDpiMode() noexcept { return mode.load(std::memory_order_relaxed); }
void InitializeDpi(bool enabled, bool startupSerialized) noexcept {
    if (!enabled) {
        mode = DpiMode::Preserved;
        Record(Event::DpiState, static_cast<unsigned>(EffectiveDpiMode()));
        return;
    }
    const auto user = GetModuleHandleW(L"user32.dll");
    if (!user) {
        Record(Event::DpiState, static_cast<unsigned>(EffectiveDpiMode()));
        return;
    }
    api.threadContext = Resolve<decltype(api.threadContext)>(user, "GetThreadDpiAwarenessContext");
    api.windowContext = Resolve<decltype(api.windowContext)>(user, "GetWindowDpiAwarenessContext");
    api.setThread = Resolve<decltype(api.setThread)>(user, "SetThreadDpiAwarenessContext");
    api.awareness = Resolve<decltype(api.awareness)>(user, "GetAwarenessFromDpiAwarenessContext");
    api.equal = Resolve<decltype(api.equal)>(user, "AreDpiAwarenessContextsEqual");
    api.windowDpi = Resolve<decltype(api.windowDpi)>(user, "GetDpiForWindow");
    int awareness = -1;
    const auto maySet = [&]() {
        bool windows=false;
        if(!EnumWindows(&FindWindow,reinterpret_cast<LPARAM>(&windows)) || windows)return false;
        return !api.threadContext || !api.awareness || api.awareness(api.threadContext())<=0;
    };
    const auto unsupported=[](DWORD error){return error==ERROR_INVALID_PARAMETER || error==120u;};
    // Auto preserves process awareness: async bootstrap cannot serialize game UI.
    if(startupSerialized && maySet()){
        using Modern=BOOL(WINAPI*)(HANDLE);
        const auto modern=Resolve<Modern>(user,"SetProcessDpiAwarenessContext");
        bool fallback=true;
        if(modern){
            if(modern(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)))){mode=DpiMode::PerMonitorV2;fallback=false;}
            else {const auto error=GetLastError();Record(Event::DpiFailure,error);fallback=unsupported(error);}
            if(fallback && maySet()){
                if(modern(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-3)))){mode=DpiMode::PerMonitor;fallback=false;}
                else {const auto error=GetLastError();Record(Event::DpiFailure,error);fallback=unsupported(error);}
            }else fallback=false;
        }
        if(fallback && maySet()){
            using SetAwareness=LONG(WINAPI*)(int);
            const auto shcore=LoadLibraryW(L"shcore.dll");
            const auto set=Resolve<SetAwareness>(shcore,"SetProcessDpiAwareness");
            if(set){const LONG result=set(2);
                if(result>=0){mode=DpiMode::PerMonitor;fallback=false;}
                else {Record(Event::DpiFailure,static_cast<unsigned>(result));fallback=result==static_cast<LONG>(0x80070057u)||result==static_cast<LONG>(0x80004001u);}
            }
            if(fallback && maySet()){
                using Legacy=BOOL(WINAPI*)();const auto legacy=Resolve<Legacy>(user,"SetProcessDPIAware");
                if(legacy){if(legacy())mode=DpiMode::System;else Record(Event::DpiFailure,GetLastError());}
            }
        }
    }
    if (api.threadContext && api.awareness) {
        const auto context = api.threadContext();
        awareness = api.awareness(context);
        if (api.equal && api.equal(context, reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4))))
            mode = DpiMode::PerMonitorV2;
        else if (awareness == 2)
            mode = DpiMode::PerMonitor;
        else if (awareness == 1)
            mode = DpiMode::System;
        else if (awareness == 0)
            mode = DpiMode::Unaware;
    } else if (mode == DpiMode::Unavailable)
        mode = DpiMode::Preserved;
    Record(Event::DpiState, static_cast<unsigned>(EffectiveDpiMode()));
}
DpiScope::DpiScope(HWND window) noexcept : DpiScope(window, SystemDpiApi(), ActiveSettings().dpi) {}
DpiScope::DpiScope(HWND window, const DpiApi &functions, bool enabled, HANDLE context) noexcept {
    if (!enabled || !functions.setThread)
        return;
    if (!context && window && functions.windowContext)
        context = functions.windowContext(window);
    if (!context)
        return;
    previous_ = functions.setThread(context);
    if (previous_)
        restore_ = functions.setThread;
    else
        Record(Event::DpiFailure, GetLastError());
}
DpiScope::~DpiScope() {
    if (restore_ && !restore_(previous_))
        Record(Event::DpiFailure, GetLastError());
}
} // namespace mif
