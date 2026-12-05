#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}

void Initialize() {}
LONGLONG MicrosSince(LONGLONG, LONGLONG *now) {
    *now = 1;
    return 0;
}
} // namespace inputclock
namespace legacy {
HWND TargetWindow() { return reinterpret_cast<HWND>(1); }
void SetTargetWindow(HWND) {}
void TrackCursor() {}
void PostButtons(USHORT, LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
} // namespace legacy
static void check(bool value, const char *why) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", why);
        std::exit(1);
    }
}
static RAWMOUSE report(LONG x, LONG y, USHORT flags = 0) {
    RAWMOUSE r{};
    r.lLastX = x;
    r.lLastY = y;
    r.usButtonFlags = flags;
    return r;
}
int main() {
    int slot = mif_test::AcquireConsumer();
    const HANDLE a = reinterpret_cast<HANDLE>(10), b = reinterpret_cast<HANDLE>(20);
    rawmouse::AccumulateMouse(report(2, 2, RI_MOUSE_LEFT_BUTTON_DOWN), a);
    rawmouse::AccumulateMouse(report(3, 3, RI_MOUSE_LEFT_BUTTON_DOWN), b);
    rawmouse::RemovePhysicalDevice(a);
    MouseSample sample{};
    rawmouse::Take(slot, &sample);
    check(sample.buttons == 1 && sample.x == 5 && sample.y == 5,
          "physical removal preserves another mouse and movement");
    rawmouse::RemovePhysicalDevice(b);
    rawmouse::Take(slot, &sample);
    check(sample.buttons == 0, "removed mouse press/latch cannot stick");
    rawmouse::AccumulateMouse(report(8, 8, RI_MOUSE_LEFT_BUTTON_DOWN), a);
    unsigned epoch = rawmouse::FocusEpoch();
    rawmouse::ForegroundEvent(rawmouse::g_focusHook, EVENT_SYSTEM_FOREGROUND, reinterpret_cast<HWND>(2), 0, 0, 0,
                              0);
    rawmouse::Take(slot, &sample);
    check(sample.x == 0 && sample.y == 0 && sample.buttons == 0 && rawmouse::FocusEpoch() != epoch,
          "brief focus excursion clears state despite foreground already restored");
    rawmouse::SetConsumerEnabled(slot, false);
    rawmouse::AccumulateMouse(report(7, 7), a);
    rawmouse::SetConsumerEnabled(slot, true);
    rawmouse::Take(slot, &sample);
    check(sample.x == 0, "unacquired epoch cannot accumulate");
    mif::Settings settings;
    settings.buttonLatch = false;
    mif::PublishSettings(settings);
    rawmouse::AccumulateMouse(report(0, 0, RI_MOUSE_LEFT_BUTTON_DOWN), a);
    rawmouse::AccumulateMouse(report(0, 0, RI_MOUSE_LEFT_BUTTON_UP), a);
    rawmouse::Take(slot, &sample);
    check(sample.buttons == 0, "ButtonLatch disabled honors physical up state");
    rawmouse::AccumulateMouse(report(0, 0, RI_MOUSE_HWHEEL), a); // zero wheel is a valid no-op
    settings.bufferedInput = true;
    mif::PublishSettings(settings);
    // Current foreground message has already left GetMessage. Only the remaining
    // two reports belong to GetRawInputBuffer. Its wire layout is explicitly x86.
    fake::rawReadable = true;
    fake::rawPacket.header.dwType = RIM_TYPEMOUSE;
    fake::rawPacket.header.dwSize = sizeof(RAWINPUT);
    fake::rawPacket.data.mouse = report(4, 4);
    fake::rawCopied = sizeof(RAWINPUT);
    fake::queueBurst = true;
    fake::messageCalls = 0;
    fake::queuedRawMessages = 2;
    boundary::rawBuffer.assign(80, 0);
    boundary::rawBufferCount = 2;
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned size = 40;
        const int delta = 5 + static_cast<int>(i);
        std::memcpy(boundary::rawBuffer.data() + 40 * i + 4, &size, 4);
        std::memcpy(boundary::rawBuffer.data() + 40 * i + 28, &delta, 4);
        std::memcpy(boundary::rawBuffer.data() + 40 * i + 32, &delta, 4);
    }
    rawmouse::g_bufferedActive = true;
    mif_test::EnsureRawCapture().RunQueuedMessages();
    rawmouse::Take(slot, &sample);
    check(sample.x == 15 && sample.y == 15 && fake::rawReads == 1 && boundary::bufferCalls == 1 &&
              fake::defaultRawCalls == 1 && fake::peeked == 0,
          "individual current message and buffered remainder exactly once");
    boundary::bufferFailure = true;
    rawmouse::g_bufferedActive = true;
    rawmouse::DrainBufferedInput();
    check(!rawmouse::g_bufferedActive && !rawmouse::g_captureFault,
          "API error disables only batch path before consumption");
    rawmouse::ReleaseSlot(slot);
    std::puts("PASS: hot plug, focus epoch, disabled consumer, latch and Raw Input queue "
              "ownership/fallback");
}
