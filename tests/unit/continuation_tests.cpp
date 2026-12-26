// Actual proxy/capture/legacy source, with explicit Win32/COM boundary doubles.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include "directinput_device_stub.h"
#include "mouse_format_fixture.h"
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#ifndef MIF_MOUSE_SOURCE_PATH
#define MIF_MOUSE_SOURCE_PATH "../../src/mouse_device.cpp"
#endif
#include MIF_MOUSE_SOURCE_PATH
#ifndef MIF_LEGACY_SOURCE_PATH
#define MIF_LEGACY_SOURCE_PATH "../../src/legacy_messages.cpp"
#endif
#include MIF_LEGACY_SOURCE_PATH
namespace inputclock {
void Initialize() {}
LONGLONG MicrosSince(LONGLONG, LONGLONG* now) {
    static LONGLONG tick = 1;
    *now = ++tick;
    return 3000;
}
LONGLONG MicrosBetween(LONGLONG start, LONGLONG end) noexcept { return (end-start)*3000; }
} // namespace inputclock
static void check(bool ok, const char* why) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", why);
        std::exit(1);
    }
}
static unsigned errors = 0, lastCode = 0;
static void Sink(mif::Event event, unsigned count, unsigned code, void*) noexcept {
    if (std::strcmp(mif::EventName(event), "legacy.post_failed") == 0) {
        errors += count;
        lastCode = code;
    }
}
static int Coord(LPARAM value, unsigned shift) {
    return static_cast<SHORT>((static_cast<std::uintptr_t>(value) >> shift) & 0xffffu);
}
static void Prepare(RawMouseDevice* device) {
    MouseFormatFixture format;
    check(device->SetDataFormat(&format.format) == DI_OK, "format");
    check(device->SetCooperativeLevel(reinterpret_cast<HWND>(1), DISCL_FOREGROUND) == DI_OK,
          "cooperative window");
    check(device->Acquire() == DI_OK, "initial acquisition");
}

namespace {
SRWLOCK* cursorLock=nullptr;
std::mutex acquirePause;
std::condition_variable acquireChanged;
bool aboutToRequest=false, resumeAcquire=false;
thread_local bool identifyCursorLock=false, pauseAtCursorLock=false;

void PauseDuringAcquire(SRWLOCK* lock) {
    if (identifyCursorLock) cursorLock=lock;
    if (!pauseAtCursorLock || lock!=cursorLock) return;
    std::unique_lock<std::mutex> wait(acquirePause);
    aboutToRequest=true;
    acquireChanged.notify_all();
    acquireChanged.wait(wait, [] { return resumeAcquire; });
}
}

static void StopBeforeCursorRequest() {
    auto& capture=mif_test::EnsureRawCapture();
    mif::Settings settings;
    settings.safeFallback=false;
    mif::PublishSettings(settings);
    TestDirectInput inner;
    auto* device=new RawMouseDevice(&inner, false);
    MouseFormatFixture format;
    check(device->SetDataFormat(&format.format)==DI_OK &&
          device->SetCooperativeLevel(reinterpret_cast<HWND>(1), DISCL_FOREGROUND|DISCL_EXCLUSIVE)==DI_OK,
          "exclusive candidate is ready for Raw Acquire");

    fake::beforeSrwLock=PauseDuringAcquire;
    identifyCursorLock=true;
    mif::RefreshCursorClip();
    identifyCursorLock=false;
    HRESULT acquisition=DIERR_INPUTLOST;
    std::thread acquiring([&] {
        pauseAtCursorLock=true;
        acquisition=device->Acquire();
    });
    {
        std::unique_lock<std::mutex> wait(acquirePause);
        acquireChanged.wait(wait, [] { return aboutToRequest; });
    }
    const bool admitted=rawmouse::g_receivingMask.load()!=0;
    capture.Stop();
    {
        std::lock_guard<std::mutex> wait(acquirePause);
        resumeAcquire=true;
    }
    acquireChanged.notify_all();
    acquiring.join();
    fake::beforeSrwLock=nullptr;

    RECT clip{};
    check(admitted && acquisition==DI_OK && inner.acquireCalls==0,
          "exclusive Acquire published Raw admission before the stop");
    check(GetClipCursor(&clip) && clip.left==-1920 && clip.right==1920,
          "Acquire waiting at cursor admission cannot restore confinement after worker exit");
    DIMOUSESTATE output{};
    check(device->GetDeviceState(sizeof(output), &output)==DIERR_INPUTLOST && inner.stateCalls==0,
          "post-stop state read reports loss with fallback disabled");
    device->Release();
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const char* mode = argv[1];
    if (std::strncmp(mode, "wheel_", 6) == 0) {
        legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
        const bool both = std::strcmp(mode, "wheel_both") == 0;
        const bool fine = std::strcmp(mode, "wheel_small_negative") == 0;
        if (std::strcmp(mode, "wheel_client_independent") == 0)
            boundary::clientConversionFailure = true;
        legacy::PostButtons(static_cast<USHORT>((fine ? RI_MOUSE_HWHEEL : RI_MOUSE_WHEEL) |
                                                (both ? RI_MOUSE_HWHEEL : 0u)),
                            fine ? -15 : 120);
        check(boundary::posts.size() == (both ? 2u : 1u),
              "each wheel flag must be posted exactly once, independently of client conversion");
        for (const auto& message : boundary::posts) {
            check(Coord(message.lParam, 0) == -720 && Coord(message.lParam, 16) == 800,
                  "wheel screen coordinates must not use client-clamped coordinates");
            check(static_cast<SHORT>(message.wParam >> 16) == (fine ? -15 : 120),
                  "wheel delta preserved");
        }
        if (both)
            check(boundary::posts[0].message == WM_MOUSEWHEEL &&
                      boundary::posts[1].message == WM_MOUSEHWHEEL,
                  "both wheel axes preserved");
    } else if (std::strcmp(mode, "background_release_wparam") == 0) {
        const int slot=mif_test::AcquireConsumer();
        legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
        rawmouse::EnsureRegistration(fake::rawOwner);
        check((fake::rawFlags & RIDEV_NOLEGACY) == RIDEV_NOLEGACY, "legacy synthesis active for the game");
        RAWMOUSE m{};
        m.usButtonFlags=RI_MOUSE_RIGHT_BUTTON_DOWN|RI_MOUSE_BUTTON_4_DOWN;
        rawmouse::AccumulateMouse(m,reinterpret_cast<HANDLE>(17));
        check(!boundary::posts.empty(), "foreground button messages were actually posted");
        boundary::posts.clear();
        fake::rawReadable=true;
        fake::rawPacket.header.dwType=RIM_TYPEMOUSE;
        fake::rawPacket.header.dwSize=sizeof(RAWINPUT);
        fake::rawPacket.header.hDevice=reinterpret_cast<HANDLE>(17);
        fake::rawPacket.header.wParam=RIM_INPUTSINK;
        fake::rawPacket.data.mouse.usButtonFlags=RI_MOUSE_RIGHT_BUTTON_UP;
        rawmouse::RawInputWndProc(fake::rawOwner,WM_INPUT,RIM_INPUTSINK,0);
        check(boundary::posts.empty(), "a delayed background UP must not post a mouse message");
        m.usButtonFlags=RI_MOUSE_WHEEL;m.usButtonData=120;
        rawmouse::AccumulateMouse(m,reinterpret_cast<HANDLE>(17));
        check(!boundary::posts.empty() && boundary::posts.back().message==WM_MOUSEWHEEL &&
              (boundary::posts.back().wParam&0xffffu)==MK_XBUTTON1,
              "next wheel carries still-held X, not silently released right button");
        m.usButtonFlags=RI_MOUSE_RIGHT_BUTTON_DOWN;
        rawmouse::AccumulateMouse(m,reinterpret_cast<HANDLE>(17));
        check(boundary::posts.back().message==WM_RBUTTONDOWN, "missing legacy UP cannot seed a double-click");
        rawmouse::ReleaseSlot(slot);
    } else if (std::strcmp(mode, "cursor_retry") == 0) {
        legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
        boundary::postFailure = true;
        SetLastError(1816);
        legacy::TrackCursor();
        check(boundary::posts.empty(), "failed post is not delivered");
        boundary::postFailure = false;
        legacy::TrackCursor();
        check(boundary::posts.size() == 1 && boundary::posts[0].message == WM_MOUSEMOVE,
              "same stationary coordinate retries after a failed cursor post");
        legacy::TrackCursor();
        check(boundary::posts.size() == 1, "successful cursor position remains deduplicated");
    } else if (std::strcmp(mode, "post_diagnostic") == 0) {
        legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
        boundary::postFailure = true;
        SetLastError(1816);
        legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_LEFT_BUTTON_UP, 0);
        mif::DrainDiagnostics(Sink, nullptr);
        check(errors == 2 && lastCode == 1816,
              "failed button posts are aggregated with original error code");
        boundary::postFailure = false;
        legacy::TrackCursor();
        for (const auto& p : boundary::posts)
            check(p.message == WM_MOUSEMOVE, "failed clicks must never be replayed");
    } else if (std::strcmp(mode, "failed_down_double") == 0) {
        legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
        boundary::postFailure = true;
        legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_LEFT_BUTTON_UP, 0);
        boundary::postFailure = false;
        legacy::PostButtons(RI_MOUSE_LEFT_BUTTON_DOWN, 0);
        check(boundary::posts.size() == 1 && boundary::posts[0].message == WM_LBUTTONDOWN,
              "undelivered down must not seed a fabricated double-click");
    } else if (std::strcmp(mode, "stop_before_clip_request") == 0) {
        StopBeforeCursorRequest();
    } else {
        mif_test::EnsureRawCapture();
        TestDirectInput inner;
        auto* device = new RawMouseDevice(&inner, false);
        Prepare(device);
        if (std::strcmp(mode, "foreground_reacquire") == 0) {
            fake::foregroundWindow = reinterpret_cast<HWND>(2);
            check(device->Acquire() == DIERR_OTHERAPPHASPRIO,
                  "already-acquired cache cannot hide current foreground loss");
        } else if (std::strcmp(mode, "epoch_reacquire") == 0) {
            rawmouse::FlushFocusEpoch(true);
            check(device->Acquire() == DI_OK,
                  "direct reacquire after focus excursion must establish a fresh epoch");
            DIMOUSESTATE sample{};
            check(device->GetDeviceState(sizeof(sample), &sample) == DI_OK,
                  "reacquire must not require an extra INPUTLOST read");
        } else if (std::strcmp(mode, "poll_focus") == 0) {
            rawmouse::FlushFocusEpoch(true);
            check(device->Poll() == DIERR_INPUTLOST, "Poll must report acquisition loss");
            check(device->Poll() == DIERR_NOTACQUIRED, "lost acquisition is revoked once");
        } else if (std::strcmp(mode, "poll_capture") == 0) {
            rawmouse::g_captureFault = true;
            device->Poll();
            check(inner.acquireCalls == 1 && inner.pollCalls == 1,
                  "Poll detects capture failure and delegates after one native acquisition");
        } else if (std::strcmp(mode, "fault_reacquire") == 0) {
            rawmouse::g_captureFault = true;
            check(device->Acquire() == DI_OK && inner.acquireCalls == 1,
                  "Acquire cannot hide capture failure or acquire native twice");
        } else if (std::strcmp(mode, "overlay_pause") == 0) {
            fake::ntdllAvailable = true;
            boundary::driverOverlay = true;
            fake::rawOwner = reinterpret_cast<HWND>(90);
            rawmouse::EnsureRegistration(rawmouse::g_window);
            DIMOUSESTATE sample{};
            sample.lX = 123;
            check(device->Poll() == DIERR_INPUTLOST && device->Acquire() == DIERR_INPUTLOST &&
                  device->GetDeviceState(sizeof(sample), &sample) == DIERR_INPUTLOST,
                  "overlay ownership suspends Raw acquisition, polling and reads");
            check(inner.acquireCalls == 0 && inner.stateCalls == 0 && sample.lX == 123,
                  "recognized overlay pause preserves native state and caller storage");
            fake::rawOwner = nullptr;
            boundary::driverOverlay = false;
            rawmouse::EnsureRegistration(rawmouse::g_window);
            check(device->Poll() == DI_NOEFFECT && device->Acquire() == S_FALSE &&
                  device->GetDeviceState(sizeof(sample), &sample) == DI_OK && sample.lX == 0,
                  "verified Raw registration resumes an acquired device with a fresh stream");
        } else if (std::strcmp(mode, "native_target") == 0 ||
                   std::strcmp(mode, "inactive_target") == 0) {
            check(legacy::TargetWindow() == reinterpret_cast<HWND>(1), "game target established");
            TestDirectInput other;
            auto* second = new RawMouseDevice(&other, false);
            check(second->SetCooperativeLevel(reinterpret_cast<HWND>(2),
                                              std::strcmp(mode, "native_target") == 0
                                                  ? DISCL_BACKGROUND
                                                  : DISCL_FOREGROUND) == DI_OK,
                  "second cooperative level");
            check(legacy::TargetWindow() == reinterpret_cast<HWND>(1),
                  "native or unacquired consumer cannot steal the gameplay legacy target");
            RAWMOUSE report{};
            report.lLastX = 3;
            report.lLastY = 3;
            rawmouse::AccumulateMouse(report);
            DIMOUSESTATE sample{};
            check(device->GetDeviceState(sizeof(sample), &sample) == DI_OK && sample.lX == 3 &&
                      sample.lY == 3,
                  "secondary configuration cannot disable primary raw input");
            second->Release();
        } else if (std::strcmp(mode, "native_setters") == 0) {
            void* alias = nullptr;
            check(device->QueryInterface(IID_IUnknown, &alias) == DI_OK, "native alias");
            check(static_cast<IUnknown*>(alias) != nullptr, "alias pointer");
            inner.Unacquire();
            MouseFormatFixture f;
            check(device->SetDataFormat(&f.format) == DI_OK,
                  "native alias can unacquire without updating proxy cache; native format decides");
            check(device->SetEventNotification(nullptr) == DI_OK,
                  "native event setter decides actual acquisition state");
            check(device->SetCooperativeLevel(reinterpret_cast<HWND>(2), DISCL_BACKGROUND) == DI_OK,
                  "native cooperative setter decides actual acquisition state");
            check(device->SetActionMap(nullptr, nullptr, 0) == DI_OK,
                  "native action-map setter decides actual acquisition state");
            static_cast<IUnknown*>(alias)->Release();
        } else if (std::strcmp(mode, "lost_setter") == 0) {
            rawmouse::FlushFocusEpoch(true);
            MouseFormatFixture f;
            check(device->SetDataFormat(&f.format) == DI_OK,
                  "focus-lost raw acquisition cannot reject a valid format change as acquired");
        } else if (std::strcmp(mode, "idempotent_acquire") == 0) {
            RAWMOUSE report{};
            report.lLastX = 2;
            report.lLastY = 2;
            rawmouse::AccumulateMouse(report);
            check(device->Acquire() == S_FALSE, "valid acquisition remains idempotent");
            DIMOUSESTATE sample{};
            device->GetDeviceState(sizeof(sample), &sample);
            check(sample.lX == 2 && sample.lY == 2,
                  "idempotent acquire preserves pending movement");
        } else if (std::strcmp(mode, "fault_acquire_error") == 0) {
            rawmouse::g_captureFault = true;
            inner.acquireResult = DIERR_OTHERAPPHASPRIO;
            check(device->Acquire() == DIERR_OTHERAPPHASPRIO && inner.acquireCalls == 1,
                  "native acquire error is propagated once on capture loss");
        } else if (std::strcmp(mode, "fault_no_fallback") == 0) {
            mif::Settings settings;
            settings.safeFallback = false;
            mif::PublishSettings(settings);
            rawmouse::g_captureFault = true;
            check(device->Poll() == DIERR_INPUTLOST && inner.pollCalls == 0 &&
                      inner.acquireCalls == 0,
                  "disabled fallback never calls native input on capture loss");
        } else if (std::strcmp(mode, "data_focus") == 0) {
            rawmouse::FlushFocusEpoch(true);
            DWORD count = 0;
            check(device->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), nullptr, &count, 0) ==
                      DIERR_INPUTLOST,
                  "unbuffered read still observes acquisition loss");
        } else if (std::strcmp(mode, "data_capture_failure") == 0) {
            rawmouse::g_captureFault = true;
            DWORD count = 0;
            device->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), nullptr, &count, 0);
            check(inner.acquireCalls == 1 && inner.dataCalls == 1,
                  "GetDeviceData also falls back consistently on capture failure");
        } else if (std::strcmp(mode, "secondary_acquire_fail") == 0) {
            TestDirectInput other;
            auto* second = new RawMouseDevice(&other, false);
            MouseFormatFixture f;
            second->SetDataFormat(&f.format);
            second->SetCooperativeLevel(reinterpret_cast<HWND>(2), DISCL_FOREGROUND);
            check(second->Acquire() == DIERR_OTHERAPPHASPRIO &&
                      legacy::TargetWindow() == reinterpret_cast<HWND>(1),
                  "failed secondary acquisition preserves primary target");
            second->Release();
        } else
            return 2;
        device->Release();
    }
    std::printf("PASS: continuation %s\n", mode);
}
