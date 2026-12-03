// Core Raw Input replacement for immediate ANSI DirectInput mice. Unsupported
// contracts retain the original device. Camera patches are a separate opt-in
// experiment and do not modify menu cursor counts.

#include "mouse_device.h"
#include "raw_input.h"
#include "hooks.h"
#include "logger.h"
#include "runtime.h"
#include "dpi_awareness.h"
#include "sensitivity_fix.h"

#include "MinHook.h"

#include <windows.h>
#include <dinput.h>

#include <new>
#include <memory>
#ifdef MIF_HOST_TESTING
#include <thread_crt_stub.h>
#else
#include <process.h>
#endif
#include <cerrno>

namespace {

constexpr int kVtableCreateDevice = 3;

using DirectInput8CreateFn = HRESULT(WINAPI*)(HINSTANCE instance,
                                              DWORD version, REFIID riid,
                                              LPVOID* out, LPUNKNOWN outer);
using CreateDeviceAFn = HRESULT(STDMETHODCALLTYPE*)(
    IDirectInput8A* self, REFGUID guid, LPDIRECTINPUTDEVICE8A* device,
    LPUNKNOWN outer);
using CreateDeviceWFn = HRESULT(STDMETHODCALLTYPE*)(
    IDirectInput8W* self, REFGUID guid, LPDIRECTINPUTDEVICE8W* device,
    LPUNKNOWN outer);

mif::HookSlot g_exportHook, g_createHookA, g_createHookW;
std::atomic<mif::InitState> g_initialization{mif::InitState::Dormant};
HMODULE g_dinput8Lifetime=nullptr; // One process-lifetime reference owned by retained hooks/trampolines.
mif::Settings g_settings; // Immutable before release-publishing the first trampoline.

// Wraps a freshly created system mouse device. The real device is kept alive
// inside the proxy, so the reference the caller was given is transferred, not
// released. If anything is unavailable the caller keeps the unmodified
// DirectInput device and the game behaves exactly as it would without the
// plugin.
void* WrapMouseDevice(void* device, bool unicode) {
    // Unicode devices retain their native interface and full encoding contract.
    if (unicode || !g_settings.enabled || !g_settings.rawInput || !rawmouse::Start()) {
        return device;
    }

    auto* inner = static_cast<IDirectInputDevice8A*>(device);
    auto* proxy = new (std::nothrow) RawMouseDevice(inner, unicode);
    if (!proxy) {
        return device;
    }

    return static_cast<IDirectInputDevice8A*>(proxy);
}

bool ShouldWrap(REFGUID guid, LPUNKNOWN outer) {
    // Aggregation is not supported by the proxy, and only the system mouse is
    // interesting; keyboards and game controllers report at rates that never
    // caused the problem this plugin exists for.
    return outer == nullptr && IsEqualGUID(guid, GUID_SysMouse);
}

HRESULT STDMETHODCALLTYPE HookedCreateDeviceA(IDirectInput8A* self,
                                              REFGUID guid,
                                              LPDIRECTINPUTDEVICE8A* device,
                                              LPUNKNOWN outer) {
    const auto original = reinterpret_cast<CreateDeviceAFn>(g_createHookA.trampoline.load(std::memory_order_acquire));
    if (!original) return DIERR_NOTINITIALIZED;
    HRESULT result = original(self, guid, device, outer);
    if (FAILED(result) || !device || !*device || !ShouldWrap(guid, outer)) {
        return result;
    }

    *device =
        static_cast<LPDIRECTINPUTDEVICE8A>(WrapMouseDevice(*device, false));
    return result;
}

HRESULT STDMETHODCALLTYPE HookedCreateDeviceW(IDirectInput8W* self,
                                              REFGUID guid,
                                              LPDIRECTINPUTDEVICE8W* device,
                                              LPUNKNOWN outer) {
    const auto original = reinterpret_cast<CreateDeviceWFn>(g_createHookW.trampoline.load(std::memory_order_acquire));
    if (!original) return DIERR_NOTINITIALIZED;
    HRESULT result = original(self, guid, device, outer);
    if (FAILED(result) || !device || !*device || !ShouldWrap(guid, outer)) {
        return result;
    }

    *device =
        static_cast<LPDIRECTINPUTDEVICE8W>(WrapMouseDevice(*device, true));
    return result;
}

void* VtableEntry(void* object, int index) {
    void** vtable = *reinterpret_cast<void***>(object);
    return vtable[index];
}

void HookCreateDevice(void* object, bool unicode) {
    void* target = VtableEntry(object, kVtableCreateDevice);
    void* detour = unicode ? reinterpret_cast<void*>(&HookedCreateDeviceW) : reinterpret_cast<void*>(&HookedCreateDeviceA);
    // On failure the caller keeps the valid, original DirectInput object.
    if(mif::InstallHook(unicode ? g_createHookW : g_createHookA, target, detour))
        mif::Record(unicode?mif::Event::HookCreateWReady:mif::Event::HookCreateAReady);
}

HRESULT WINAPI HookedDirectInput8Create(HINSTANCE instance, DWORD version,
                                        REFIID riid, LPVOID* out,
                                        LPUNKNOWN outer) {
    const auto original = reinterpret_cast<DirectInput8CreateFn>(g_exportHook.trampoline.load(std::memory_order_acquire));
    if (!original) return DIERR_NOTINITIALIZED;
    mif::Record(mif::Event::DirectInputIntercepted);
    HRESULT result = original(instance, version, riid, out, outer);
    if (FAILED(result) || !out || !*out) {
        return result;
    }

    if (IsEqualIID(riid, IID_IDirectInput8A)) {
        HookCreateDevice(*out, false);
    } else if (IsEqualIID(riid, IID_IDirectInput8W)) {
        HookCreateDevice(*out, true);
    }

    return result;
}

unsigned WINAPI Initialize(LPVOID context) {
    auto expected = mif::InitState::Dormant;
    if (!g_initialization.compare_exchange_strong(expected, mif::InitState::Starting, std::memory_order_acq_rel)) return 0;
    const auto module = static_cast<HMODULE>(context);
    constexpr DWORD capacity = 32768;
    const std::unique_ptr<wchar_t[]> paths(new(std::nothrow) wchar_t[capacity * 2]{});
    if (!paths) {
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        OutputDebugStringA("ModernInputFix: startup path allocation failed\n");
        return 0;
    }
    wchar_t* configPath = paths.get();
    wchar_t* logPath = paths.get() + capacity;
    if (mif::SiblingPath(module, L"ModernInputFix.ini", configPath, capacity)) g_settings = mif::LoadSettings(configPath);
    else { g_settings.enabled = false; ++g_settings.issues; }
    mif::PublishSettings(g_settings);
    mif::ConfigureSensitivity(g_settings);
    if(g_settings.enabled) mif::InitializeDpi(g_settings.dpi);
    const bool logPathKnown = mif::SiblingPath(module, L"ModernInputFix.log", logPath, capacity);
    if (g_settings.issues) mif::Record(mif::Event::ConfigIssues, g_settings.issues);
    if (!mif::StartDiagnostics(logPathKnown ? logPath : nullptr, g_settings.debug||g_settings.logInputStatistics, g_settings.logErrors)) OutputDebugStringA("ModernInputFix: continuing without file diagnostics\n");
    mif::Record(mif::Event::Startup);
    if (!g_settings.enabled || !g_settings.rawInput) {
        mif::Record(mif::Event::Disabled);
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) {
        mif::Record(mif::Event::HookCreateFailed, static_cast<unsigned>(status));
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    HMODULE dinput8 = LoadLibraryW(L"dinput8.dll");
    if (!dinput8) {
        mif::Record(mif::Event::DinputLoadFailed, GetLastError());
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    void* create = reinterpret_cast<void*>(GetProcAddress(dinput8, "DirectInput8Create"));
    if (!create) {
        mif::Record(mif::Event::MissingExport, GetLastError());
        if (!FreeLibrary(dinput8)) {g_dinput8Lifetime=dinput8;mif::Record(mif::Event::CleanupFailed, GetLastError());}
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    if (!mif::InstallHook(g_exportHook, create, reinterpret_cast<void*>(&HookedDirectInput8Create))) {
        // Retain the module when failed activation may leave trampoline readers.
        if (g_exportHook.state.load(std::memory_order_acquire)==mif::HookState::Created) g_dinput8Lifetime=dinput8;
        else if(!FreeLibrary(dinput8)){g_dinput8Lifetime=dinput8;mif::Record(mif::Event::CleanupFailed,GetLastError());}
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    g_dinput8Lifetime=dinput8;
    mif::Record(mif::Event::HookExportReady);
    // Export ready; per-device hooks and capture publish their own states.
    g_initialization.store(mif::InitState::Ready, std::memory_order_release);
    return 0;
}

// The plugin hooks a dinput8 export and a dinput8 vtable entry, and hands the
// game a device object that lives in this module. None of that can be
// withdrawn safely once the game holds the device, so the module is pinned and
// a FreeLibrary on it becomes a no-op.
bool PinSelf() {
    HMODULE pinned = nullptr;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN |
                           GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       reinterpret_cast<LPCWSTR>(&PinSelf), &pinned) != FALSE;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) {
        return TRUE;
    }

    // Static CRT needs its DLL thread notifications. Do not disable them.
    if (!PinSelf()) {
        mif::Record(mif::Event::PinFailed, GetLastError());
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        OutputDebugStringA("ModernInputFix: module pin failed; initialization skipped\n");
        return TRUE;
    }

    // DllMain runs under the loader lock and the initialization below loads
    // dinput8 and starts a thread, so it is moved off this call.
    HANDLE thread =
        reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, &Initialize, instance, 0, nullptr));
    if (thread) {
        if (!CloseHandle(thread)) mif::Record(mif::Event::CleanupFailed, GetLastError());
    } else {
        mif::Record(mif::Event::BootstrapThreadFailed, static_cast<unsigned>(errno));
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        OutputDebugStringA("ModernInputFix: bootstrap thread creation failed\n");
    }

    return TRUE;
}

namespace mif {
InitState GetInitializationState() noexcept { return g_initialization.load(std::memory_order_acquire); }
}
