#include "cursor_fix.h"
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
bool owned = false, contested = false;
RECT ownedRect{};
HWND ownedWindow = nullptr, lastForeground = nullptr;
bool Same(const RECT &a, const RECT &b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}
bool ReleaseOwned() {
    if (!owned)
        return true;
    DpiScope context(ownedWindow);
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
    return true;
}
void RefreshLocked() {
    const HWND foreground = GetForegroundWindow();
    if (foreground != lastForeground) {
        contested = false;
        lastForeground = foreground;
    }
    HWND target = nullptr;
    if (ActiveSettings().fixCursorClip)
        for (const auto &request : requests)
            if (request.enabled && request.window && IsWindow(request.window)) {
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
    RECT current{};
    if (!GetClipCursor(&current)) {
        Record(Event::CursorFailure, GetLastError());
        return;
    }
    if (owned && !Same(current, ownedRect)) {
        owned = false;
        contested = true;
    }
    if (contested)
        return;
    const LONG left = GetSystemMetrics(SM_XVIRTUALSCREEN),
               top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const RECT desktop{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                       top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    // A confinement not installed by us is never overwritten.
    if (!owned && !Same(current, desktop)) {
        contested = true;
        return;
    }
    RECT client{};
    if (!GetClientRect(target, &client) || client.right <= client.left ||
        client.bottom <= client.top) {
        ReleaseOwned();
        return;
    }
    POINT a{client.left, client.top}, b{client.right, client.bottom};
    if (!ClientToScreen(target, &a) || !ClientToScreen(target, &b))
        return;
    const RECT desired{a.x, a.y, b.x, b.y};
    if (owned && Same(desired, ownedRect))
        return;
    if (ClipCursor(&desired)) {
        owned = true;
        ownedRect = desired;
        ownedWindow = target;
    } else
        Record(Event::CursorFailure, GetLastError());
}
} // namespace
void SetCursorRequest(int owner, HWND window, bool enabled) noexcept {
    if (owner < 0 || owner >= 8)
        return;
    Lock lock;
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
