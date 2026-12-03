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
    std::puts("PASS: concurrent target publication, capture-owned cursor metrics and negative "
              "screen origin");
}
