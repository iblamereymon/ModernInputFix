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
#include <cstring>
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
// The native Win32 entry has the same stack signature for ANSI and Unicode.
// Only a positively identified ANSI receiver can give the output a C++ type.
using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(void* self, REFGUID guid,
                                                   void* device, LPUNKNOWN outer);

mif::HookSlot g_exportHook, g_createHookA;
SRWLOCK g_createHookLock=SRWLOCK_INIT;
std::atomic<mif::InitState> g_initialization{mif::InitState::Dormant};
HMODULE g_dinput8Lifetime=nullptr;
HMODULE g_exportImageLifetime=nullptr, g_createImageLifetime=nullptr;
mif::Settings g_settings; // Immutable before release-publishing the first trampoline.

class CreateHookLock {
public:
    CreateHookLock() { AcquireSRWLockExclusive(&g_createHookLock); }
    ~CreateHookLock() { ReleaseSRWLockExclusive(&g_createHookLock); }
};

void ReleaseImage(HMODULE module) {
    if (module && !FreeLibrary(module))
        mif::Record(mif::Event::CleanupFailed, GetLastError());
}

HMODULE RetainExecutableImage(void* target) {
    HMODULE image=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           reinterpret_cast<LPCWSTR>(target), &image)) {
        mif::Record(mif::Event::HookCreateFailed, GetLastError());
        return nullptr;
    }
    MEMORY_BASIC_INFORMATION memory{};
    if (VirtualQuery(target, &memory, sizeof(memory)) &&
        memory.State == MEM_COMMIT && memory.Type == MEM_IMAGE && memory.AllocationBase == image &&
        !(memory.Protect & PAGE_GUARD)) {
        const DWORD access = memory.Protect & 0xffu;
        if (access == PAGE_EXECUTE || access == PAGE_EXECUTE_READ ||
            access == PAGE_EXECUTE_READWRITE || access == PAGE_EXECUTE_WRITECOPY)
            return image;
    }
    mif::Record(mif::Event::HookCreateFailed, ERROR_INVALID_DATA);
    ReleaseImage(image);
    return nullptr;
}

bool MayRetainTrampoline(const mif::HookSlot& hook) {
    const auto state=hook.state.load(std::memory_order_acquire);
    return state == mif::HookState::Created || state == mif::HookState::Enabled;
}

// Wraps a freshly created system mouse device. The real device is kept alive
// inside the proxy, so the reference the caller was given is transferred, not
// released. If anything is unavailable the caller keeps the unmodified
// DirectInput device and the game behaves exactly as it would without the
// plugin.
IDirectInputDevice8A* WrapMouseDevice(IDirectInputDevice8A* device) {
    if (!g_settings.enabled || !g_settings.rawInput) {
        return device;
    }
    if(!rawmouse::Start()){
        mif::SuspendDynamicSensitivity();
        return device;
    }

    auto* proxy = new (std::nothrow) RawMouseDevice(device, false);
    if (!proxy) {
        mif::SuspendDynamicSensitivity();
        return device;
    }

    return static_cast<IDirectInputDevice8A*>(proxy);
}

void* VtableEntry(void* object, int index) {
    void* const* vtable=nullptr;
    std::memcpy(&vtable, object, sizeof(vtable));
    return vtable[index];
}

void* UnambiguousAnsiTarget(void* receiver) {
    auto* factory=static_cast<IUnknown*>(receiver);
    void* ansi=nullptr;
    if (FAILED(factory->QueryInterface(IID_IDirectInput8A, &ansi)) || !ansi)
        return nullptr;
    const bool isAnsi=ansi == receiver;
    static_cast<IUnknown*>(ansi)->Release();
    if (!isAnsi)
        return nullptr;

    void* wide=nullptr;
    if (FAILED(factory->QueryInterface(IID_IDirectInput8W, &wide)) || !wide)
        return nullptr;
    void* target=VtableEntry(receiver, kVtableCreateDevice);
    const bool shared=wide == receiver || VtableEntry(wide, kVtableCreateDevice) == target;
    static_cast<IUnknown*>(wide)->Release();
    return shared ? nullptr : target;
}

HRESULT STDMETHODCALLTYPE HookedCreateDeviceA(void* self, REFGUID guid, void* output,
                                               LPUNKNOWN outer) {
    const auto original = reinterpret_cast<CreateDeviceFn>(g_createHookA.trampoline.load(std::memory_order_acquire));
    if (!original) return DIERR_NOTINITIALIZED;
    const HRESULT result = original(self, guid, output, outer);
    if (FAILED(result) || !output || !IsEqualGUID(guid, GUID_SysMouse)) return result;
    // Another receiver may call the same implementation with a Unicode output.
    // Inspect the Win32 pointer value without accessing it through an ANSI type.
    void* native=nullptr;
    std::memcpy(&native, output, sizeof(native));
    if (native) {
        // Aggregated output belongs to its controlling IUnknown. Never
        // classify or wrap it, but a successful system mouse is still native.
        if (!outer && UnambiguousAnsiTarget(self) == g_createHookA.target) {
            auto* device=static_cast<LPDIRECTINPUTDEVICE8A*>(output);
            *device=WrapMouseDevice(*device);
        } else {
            // A known system mouse escaped outside Raw ownership. Leave its
            // COM result untouched and retire process-wide camera transforms.
            mif::SuspendDynamicSensitivity();
        }
    }
    return result;
}

void InstallFactoryHook(void* target) {
    if (mif::InstallHook(g_createHookA, target, reinterpret_cast<void*>(&HookedCreateDeviceA)))
        mif::Record(mif::Event::HookCreateAReady);
}

void HookCreateDevice(void* object) {
    void* target=UnambiguousAnsiTarget(object);
    if (!target) return;
    const auto state=g_createHookA.state.load(std::memory_order_acquire);
    if (state==mif::HookState::Enabled ||
        (state==mif::HookState::Created && g_createHookA.trampoline.load(std::memory_order_acquire))) {
        // A valid published trampoline and its image survive even a failed
        // enable. Retry only that same target, under InstallHook's own gate.
        InstallFactoryHook(target);
        return;
    }

    // Never enter the loader while holding the factory guard: another
    // caller can be creating a DirectInput factory from loader context.
    HMODULE candidate=RetainExecutableImage(target);
    if (!candidate) return;
    HMODULE retired=nullptr;
    {
        CreateHookLock lock;
        InstallFactoryHook(target);
        if (!MayRetainTrampoline(g_createHookA)) {
            // This only drops a previous lease if a never-enabled invalid
            // hook could finally be removed. An enable attempt keeps it.
            retired=g_createImageLifetime;
            g_createImageLifetime=nullptr;
        } else if (g_createHookA.target==target && !g_createImageLifetime) {
            g_createImageLifetime=candidate;
            candidate=nullptr;
        }
    }
    ReleaseImage(candidate);
    ReleaseImage(retired);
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

    if (!outer && IsEqualIID(riid, IID_IDirectInput8A))
        HookCreateDevice(*out);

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
    if (!mif::StartDiagnostics(logPathKnown ? logPath : nullptr, g_settings)) OutputDebugStringA("ModernInputFix: continuing without file diagnostics\n");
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
    HMODULE exportImage=RetainExecutableImage(create);
    if (!exportImage) {
        ReleaseImage(dinput8);
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    if (!mif::InstallHook(g_exportHook, create, reinterpret_cast<void*>(&HookedDirectInput8Create))) {
        // Retain the module when failed activation may leave trampoline readers.
        if (MayRetainTrampoline(g_exportHook)) {
            g_dinput8Lifetime=dinput8;
            g_exportImageLifetime=exportImage;
        } else {
            ReleaseImage(exportImage);
            ReleaseImage(dinput8);
        }
        g_initialization.store(mif::InitState::Fallback, std::memory_order_release);
        return 0;
    }
    g_dinput8Lifetime=dinput8;
    g_exportImageLifetime=exportImage;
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
