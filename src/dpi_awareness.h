#pragma once
#include <windows.h>
namespace mif {
enum class DpiMode : unsigned { Unavailable, Preserved, Unaware, System, PerMonitor, PerMonitorV2 };
struct DpiApi {
    HANDLE(WINAPI *threadContext)() = nullptr;
    HANDLE(WINAPI *windowContext)(HWND) = nullptr;
    HANDLE(WINAPI *setThread)(HANDLE) = nullptr;
    int(WINAPI *awareness)(HANDLE) = nullptr;
    BOOL(WINAPI *equal)(HANDLE, HANDLE) = nullptr;
    UINT(WINAPI *windowDpi)(HWND) = nullptr;
};
// Deferred ASI startup supplies no serialized pre-UI process mutation guarantee.
void InitializeDpi(bool enabled, bool startupSerialized=false) noexcept;
DpiMode EffectiveDpiMode() noexcept;
const DpiApi &SystemDpiApi() noexcept;
class DpiScope {
  public:
    explicit DpiScope(HWND window) noexcept;
    // A saved context lets cleanup use the same coordinates even after its HWND is gone.
    DpiScope(HWND window, const DpiApi &api, bool enabled, HANDLE savedContext = nullptr) noexcept;
    ~DpiScope();
    DpiScope(const DpiScope &) = delete;
    DpiScope &operator=(const DpiScope &) = delete;

  private:
    decltype(DpiApi::setThread) restore_ = nullptr;
    HANDLE previous_ = nullptr;
};
} // namespace mif
