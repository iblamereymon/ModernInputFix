#include <atomic>
#include <thread>
#include <cstdio>
#ifndef MIF_LEGACY_SOURCE_PATH
#define MIF_LEGACY_SOURCE_PATH "../../src/legacy_messages.cpp"
#endif
#include MIF_LEGACY_SOURCE_PATH
namespace inputclock {
void Initialize() {}
LONGLONG MicrosSince(LONGLONG, LONGLONG *now) {
    static LONGLONG tick = 1;
    *now = ++tick;
    return 3000;
}
} // namespace inputclock
// Simulate a transient loss of client coordinates during a simultaneous release
// and scroll (for example, when the target window is being reconfigured).
static bool CheckLostCoordinates() {
    legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
    legacy::ResetInputState();
    boundary::posts.clear();
    legacy::PostButtons(RI_MOUSE_RIGHT_BUTTON_DOWN, 0);
    boundary::clientConversionFailure = true;
    legacy::PostButtons(RI_MOUSE_RIGHT_BUTTON_UP | RI_MOUSE_WHEEL, 120);
    boundary::clientConversionFailure = false;
    legacy::TrackCursor();
    if (boundary::posts.size() != 3 || boundary::posts[0].message != WM_RBUTTONDOWN ||
        boundary::posts[1].message != WM_MOUSEWHEEL || boundary::posts[2].message != WM_MOUSEMOVE ||
        (boundary::posts[1].wParam & MK_RBUTTON) || (boundary::posts[2].wParam & MK_RBUTTON)) {
        std::fprintf(stderr, "FAIL: lost client coordinates left the released right button pressed in UI events\n");
        return false;
    }
    legacy::PostButtons(RI_MOUSE_RIGHT_BUTTON_DOWN, 0);
    if (boundary::posts.back().message != WM_RBUTTONDOWN) {
        std::fprintf(stderr, "FAIL: an undelivered release seeded a false double-click\n");
        return false;
    }
    return true;
}
static bool CheckClientAreaChanges() {
    const auto first = reinterpret_cast<HWND>(1);
    const auto next = reinterpret_cast<HWND>(2);
    legacy::SetTargetWindow(first);
    legacy::ResetInputState();
    boundary::posts.clear();
    legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_DOWN, 0);

    // The new target has no reliable client rect yet. Do not clamp/buttons
    // against window 1; scrolling still uses valid independent screen coordinates.
    legacy::SetTargetWindow(next);
    boundary::clientRectFailure = true;
    legacy::PostButtons(RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_WHEEL, 120);
    boundary::clientRectFailure = false;
    if (boundary::posts.size() != 2 || boundary::posts[1].message != WM_MOUSEWHEEL ||
        !(boundary::posts[1].wParam & MK_RBUTTON)) {
        std::fprintf(stderr, "FAIL: inaccessible target borrowed the previous window's client area\n");
        return false;
    }

    // Minimized/zero-sized clients have no usable pixel. Recovery should not
    // depend on the one-second maintenance timer or another physical click.
    boundary::emptyClientRect = true;
    legacy::PostButtons(RI_MOUSE_RIGHT_BUTTON_UP, 0);
    legacy::TrackCursor();
    if (boundary::posts.size() != 2) {
        std::fprintf(stderr, "FAIL: delivered a client message to a zero-sized client area\n");
        return false;
    }
    boundary::emptyClientRect = false;
    legacy::TrackCursor();
    if (boundary::posts.size() != 3 || boundary::posts.back().message != WM_MOUSEMOVE ||
        (boundary::posts.back().wParam & MK_RBUTTON)) {
        std::fprintf(stderr, "FAIL: motion did not recover on restoration of the client area\n");
        return false;
    }
    return true;
}
static bool CheckRecycledTarget() {
    const auto window = reinterpret_cast<HWND>(1);
    legacy::SetTargetWindow(window);
    legacy::ResetInputState();
    fake::foregroundProcessId = 1;
    legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_DOWN, 0);
    boundary::posts.clear();
    fake::foregroundProcessId = 2; // Same nonnull handle now belongs to someone else.
    legacy::TrackCursor();
    legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_UP | RI_MOUSE_WHEEL, 120);
    fake::foregroundProcessId = 1;
    if (!boundary::posts.empty()) {
        std::fprintf(stderr, "FAIL: UI input was delivered to a recycled, foreign target HWND\n");
        return false;
    }
    return true;
}
int main() {
    std::atomic<bool> go{false};
    std::thread capture([&] {
        while (!go.load())
            std::this_thread::yield();
        for (int i = 0; i < 10000; ++i) {
            legacy::TrackCursor();
            legacy::RefreshTargetMetrics();
        }
    });
    go = true;
    for (int i = 0; i < 10000; ++i)
        legacy::SetTargetWindow(reinterpret_cast<HWND>(static_cast<std::uintptr_t>(1 + i % 2)));
    capture.join();
    legacy::TrackCursor();
    for (const auto &p : boundary::posts) {
        if (p.message != WM_MOUSEMOVE)
            continue;
        const auto x = static_cast<unsigned>(p.lParam) & 0xffffu;
        const auto y = (static_cast<unsigned>(p.lParam) >> 16) & 0xffffu;
        if (p.window == reinterpret_cast<HWND>(1)) {
            if (x != 799 || y != 599)
                return 1;
        } else if (x != 1200 || y != 900)
            return 1;
    }
    if (boundary::posts.empty())
        return 1;
    if (!CheckLostCoordinates() || !CheckClientAreaChanges() || !CheckRecycledTarget()) return 1;
    std::puts("PASS: concurrent target publication, capture-owned cursor metrics and negative "
              "screen origin");
}
