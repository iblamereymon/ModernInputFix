#include "cursor_fix.h"
#include "input_window.h"
#include "dpi_awareness.h"
#include "config.h"
#include "logger.h"
namespace mif {
namespace {
struct Request {
    HWND window = nullptr;
    bool enabled = false;
};
Request requests[8];
SRWLOCK mutex = SRWLOCK_INIT;
struct Lock {
    Lock() { AcquireSRWLockExclusive(&mutex); }
    ~Lock() { ReleaseSRWLockExclusive(&mutex); }
};
bool sessionOpen = false, owned = false, contested = false;
RECT ownedRect{};
HWND ownedWindow = nullptr, lastForeground = nullptr;
HANDLE ownedContext = nullptr;
bool Same(const RECT &a, const RECT &b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}
bool SameClipContext(HANDLE current) {
    const auto& api = SystemDpiApi();
    return !api.threadContext || (current && ownedContext &&
           (current == ownedContext || (api.equal && api.equal(current, ownedContext))));
}
bool ReleaseOwned() {
    if (!owned)
        return true;
    DpiScope context(ownedWindow, SystemDpiApi(), ActiveSettings().dpi, ownedContext);
    const auto threadContext = SystemDpiApi().threadContext;
    if (threadContext && !SameClipContext(threadContext())) {
        Record(Event::CursorFailure, ERROR_INVALID_DATA);
        return false;
    }
    RECT current{};
    if (!GetClipCursor(&current)) {
        Record(Event::CursorFailure, GetLastError());
        return false;
    }
    if (Same(current, ownedRect) && !ClipCursor(nullptr)) {
        Record(Event::CursorFailure, GetLastError());
        return false;
    }
    owned = false;
    ownedWindow = nullptr;
    ownedContext = nullptr;
    return true;
}
void RefreshLocked() {
    if (!sessionOpen)
        return;
    const HWND foreground = GetForegroundWindow();
    if (foreground != lastForeground) {
        contested = false;
        lastForeground = foreground;
    }
    HWND target = nullptr;
    if (ActiveSettings().fixCursorClip)
        for (const auto &request : requests)
            if (request.enabled && IsProcessInputWindow(request.window)) {
                const HWND root = GetAncestor(request.window, GA_ROOT);
                if (foreground == (root ? root : request.window)) {
                    target = request.window;
                    break;
                }
            }
    if (!target) {
        ReleaseOwned();
        return;
    }
    DpiScope context(target);
    const auto threadContext = SystemDpiApi().threadContext;
    const HANDLE currentContext = threadContext ? threadContext() : nullptr;
    if (threadContext && !currentContext) {
        Record(Event::CursorFailure, ERROR_INVALID_DATA);
        return;
    }
    if (owned && !SameClipContext(currentContext) && !ReleaseOwned())
        return;
    if (contested)
        return;
    RECT client{};
    if (!GetClientRect(target, &client) || client.right <= client.left ||
        client.bottom <= client.top) {
        ReleaseOwned();
        return;
    }
    POINT a{client.left, client.top}, b{client.right, client.bottom};
    if (!ClientToScreen(target, &a) || !ClientToScreen(target, &b)) {
        ReleaseOwned();
        return;
    }
    const RECT desired{a.x, a.y, b.x, b.y};
    const LONG left = GetSystemMetrics(SM_XVIRTUALSCREEN),
               top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const RECT desktop{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                       top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    // Our mutex cannot serialize other processes. Recheck foreground and
    // sample the active confinement after potentially stale coordinate lookups.
    if (GetForegroundWindow() != foreground || !IsProcessInputWindow(target)) {
        ReleaseOwned();
        return;
    }
    RECT current{};
    if (!GetClipCursor(&current)) {
        Record(Event::CursorFailure, GetLastError());
        return;
    }
    if (owned && !Same(current, ownedRect)) {
        owned = false;
        ownedWindow = nullptr;
        ownedContext = nullptr;
        contested = true;
        return;
    }
    // Do not replace an observed third-party confinement.
    if (!owned && !Same(current, desktop)) {
        contested = true;
        return;
    }
    if (owned && Same(desired, ownedRect))
        return;
    if (ClipCursor(&desired)) {
        owned = true;
        ownedRect = desired;
        ownedWindow = target;
        ownedContext = currentContext;
    } else
        Record(Event::CursorFailure, GetLastError());
}
} // namespace
void OpenCaptureClipSession() noexcept {
    Lock lock;
    // Unresolved confinement retains its ownership record until rechecked.
    if (!owned)
        sessionOpen = true;
}
void CloseCaptureClipSession() noexcept {
    Lock lock;
    sessionOpen = false;
    for (auto& request : requests)
        request = {};
    contested = false;
    lastForeground = nullptr;
    // A second fresh comparison can recover a transient query or clear error.
    if (!ReleaseOwned() && !ReleaseOwned())
        Record(Event::CleanupFailed);
}
void SetCursorRequest(int owner, HWND window, bool enabled) noexcept {
    if (owner < 0 || owner >= 8)
        return;
    Lock lock;
    if (!sessionOpen)
        return;
    const bool changed = requests[owner].window != window || requests[owner].enabled != enabled;
    requests[owner] = {window, enabled};
    if (changed)
        contested = false;
    RefreshLocked();
}
void ClearCursorRequest(int owner) noexcept { SetCursorRequest(owner, nullptr, false); }
void RefreshCursorClip() noexcept {
    Lock lock;
    RefreshLocked();
}
} // namespace mif
