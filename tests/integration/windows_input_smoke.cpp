// Actual Windows headers, registration, SRW locks and event handles.
// Synthetic packets run on the capture owner. This does not exercise OS delivery
// of physical reports or the game's foreground/legacy policy.
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include "../../src/raw_input.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}

void Initialize() {}
LONGLONG MicrosSince(LONGLONG,LONGLONG* now) { *now=1; return 0; }
}
namespace legacy {
HWND TargetWindow() { return nullptr; }
void TrackCursor() {}
void PostButtons(USHORT,LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
}
namespace {
constexpr UINT kRunSyntheticReports = WM_APP + 1;
void DumpDiagnostics() {
    mif::DrainDiagnostics([](mif::Event event,unsigned count,unsigned code,void*) noexcept {
        std::printf("NATIVE_DIAGNOSTIC %s count=%u code=%u\n",mif::EventName(event),count,code);
    },nullptr);
}

bool CheckConsumers(const int* slots) {
    // The subclass handles this synchronous request on the real capture thread.
    // No queued physical report can interleave with the synthetic interval.
    rawmouse::g_foreground = true;
    rawmouse::g_lastForegroundCheckTicks = 1;
    for (int i = 0; i < 2; ++i) rawmouse::Reset(slots[i]);
    std::atomic<bool> done{false};
    std::atomic<unsigned> errors{0};
    LONGLONG sums[2]{};
    std::vector<std::thread> readers;
    for (unsigned i = 0; i < 2; ++i) readers.emplace_back([&,i] {
        do {
            MouseSample sample{};
            if (!rawmouse::Take(slots[i], &sample) || sample.x != sample.y) ++errors;
            sums[i] += sample.x;
        } while (!done.load());
        MouseSample sample{};
        if (!rawmouse::Take(slots[i], &sample) || sample.x != sample.y) ++errors;
        sums[i] += sample.x;
    });
    for (unsigned i = 0; i < 40000; ++i) {
        RAWMOUSE packet{};
        packet.lLastX = packet.lLastY = 1;
        rawmouse::AccumulateMouse(packet);
    }
    done = true;
    for (auto& reader : readers) reader.join();
    if (errors || sums[0] != 40000 || sums[1] != 40000) {
        std::printf("FAIL: native report integrity errors=%u sums=%lld/%lld\n",errors.load(),sums[0],sums[1]);
        return false;
    }

    HANDLE first = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE second = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    bool ok = first && second &&
              rawmouse::SetNotificationEvent(slots[0], first) &&
              rawmouse::SetNotificationEvent(slots[1], second);
    if (ok) {
        RAWMOUSE packet{};
        packet.lLastX = 1;
        rawmouse::AccumulateMouse(packet);
        rawmouse::SignalNotification();
        ok = WaitForSingleObject(first, 0) == WAIT_OBJECT_0 &&
             WaitForSingleObject(second, 0) == WAIT_OBJECT_0 &&
             rawmouse::SetNotificationEvent(slots[0], nullptr);
        rawmouse::AccumulateMouse(packet);
        rawmouse::SignalNotification();
        ok = ok && WaitForSingleObject(first, 0) == WAIT_TIMEOUT &&
             WaitForSingleObject(second, 0) == WAIT_OBJECT_0;
    }
    if (first && !CloseHandle(first)) ok = false;
    if (second && !CloseHandle(second)) ok = false;
    if(!ok)std::printf("FAIL: native notification contract error=%lu\n",GetLastError());
    return ok;
}

LRESULT CALLBACK SmokeWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == kRunSyntheticReports) return CheckConsumers(reinterpret_cast<const int*>(lParam));
    return rawmouse::RawInputWndProc(window, message, wParam, lParam);
}
}

int main() {
    static_assert(sizeof(void*) == 4, "Windows x86 smoke");
    mif::Settings isolated;
    isolated.fixAltTab = false;
    isolated.fixCursorClip = false;
    mif::PublishSettings(isolated);
    if (!rawmouse::Start()) { std::printf("FAIL: native capture startup error=%lu\n",GetLastError()); DumpDiagnostics(); return 1; }
    const int slots[2] = {rawmouse::AcquireSlot(), rawmouse::AcquireSlot()};
    if (!rawmouse::SetConsumerEnabled(slots[0], true) ||
        !rawmouse::SetConsumerEnabled(slots[1], true)) { std::printf("FAIL: native lease activation error=%lu\n",GetLastError()); DumpDiagnostics(); return 1; }
    const HWND window = rawmouse::g_registrationWindow.load(std::memory_order_acquire);
    const auto oldProc = SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&SmokeWindowProc));
    if (!oldProc) { std::printf("FAIL: native subclass install error=%lu\n",GetLastError()); return 1; }
    DWORD_PTR result = 0;
    const auto dispatched = SendMessageTimeoutW(window, kRunSyntheticReports, 0, reinterpret_cast<LPARAM>(slots),
                                                SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 15000, &result);
    const auto restored = SetWindowLongPtrW(window, GWLP_WNDPROC, oldProc);
    rawmouse::ReleaseSlot(slots[0]);
    rawmouse::ReleaseSlot(slots[1]);
    if (!dispatched || !restored || !result) {
        std::printf("FAIL: native synthetic dispatch completed=%ld restored=%ld result=%lu error=%lu\n",
                    static_cast<long>(dispatched),static_cast<long>(restored),static_cast<unsigned long>(result),GetLastError());
        return 1;
    }
    std::puts("PASS: Windows x86 registration/SRW/events with capture-thread synthetic reports");
}
