#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include "directinput_device_stub.h"
#include "mouse_format_fixture.h"
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#include "../../src/mouse_device.cpp"
namespace inputclock {
void Initialize() {}
LONGLONG MicrosSince(LONGLONG, LONGLONG *now) {
    *now = 1;
    return 0;
}
LONGLONG MicrosBetween(LONGLONG start, LONGLONG end) noexcept { return end-start; }
} // namespace inputclock
namespace legacy {
HWND TargetWindow() { return nullptr; }
void SetTargetWindow(HWND) {}
void TrackCursor() {}
void PostButtons(USHORT, LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
} // namespace legacy
static void check(bool b, const char *m) {
    if (!b) {
        std::fprintf(stderr, "FAIL: %s\n", m);
        std::exit(1);
    }
}
namespace {
thread_local bool focusDispatcher = false;
SRWLOCK* wakeSlotLock = nullptr;
unsigned priorFocusEpoch = 0;
std::atomic<bool> notificationBoundary{false}, resumeNotification{false};
void PauseBeforeFocusWake(SRWLOCK* lock) {
    if (focusDispatcher && lock == wakeSlotLock && rawmouse::FocusEpoch() != priorFocusEpoch &&
        !notificationBoundary.exchange(true)) {
        while (!resumeNotification.load()) std::this_thread::yield();
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    const char *mode = argv[1];
    if(!std::strcmp(mode,"capture_loss_camera")||!std::strcmp(mode,"slots_camera")){
        mif::Settings settings;settings.sensitivity=true;settings.safeFallback=false;
        mif::PublishSettings(settings);mif::ConfigureSensitivity(settings);
    }
    mif_test::EnsureRawCapture();
    TestDirectInput inner;
    auto *device = new RawMouseDevice(&inner, false);
    MouseFormatFixture fixture;
    rawmouse::g_foreground = true;
    fake::foregroundProcessId = 1;
    rawmouse::g_lastForegroundCheckTicks = 1;
    if (std::strcmp(mode, "identity") == 0) {
        void *id = nullptr;
        check(device->QueryInterface(IID_IUnknown, &id) == DI_OK && id == &inner,
              "IUnknown must be the original controlling identity");
        static_cast<IDirectInputDevice8A *>(id)->Release();
        void *unsupported = reinterpret_cast<void *>(1);
        GUID unknown{999};
        check(device->QueryInterface(unknown, &unsupported) == E_NOINTERFACE &&
                  unsupported == nullptr,
              "unknown interface forwarded with native failure");
    } else if (std::strcmp(mode, "unicode") == 0) {
        void *wide = nullptr;
        check(device->QueryInterface(IID_IDirectInputDevice8W, &wide) == DI_OK && wide == &inner,
              "Unicode must be original typed interface, never ANSI proxy pointer");
        static_cast<IDirectInputDevice8A *>(wide)->Release();
    } else if (std::strcmp(mode,"sdk_buttons")==0 || std::strcmp(mode,"wildcard_button_order")==0 || std::strcmp(mode,"named_buttons")==0) {
        const bool reordered=std::strcmp(mode,"wildcard_button_order")==0;
        for(unsigned i=3;i<7;++i){fixture.objects[i].pguid=reordered||std::strcmp(mode,"named_buttons")==0?&GUID_Button:nullptr;fixture.objects[i].dwType=DIDFT_BUTTON|DIDFT_ANYINSTANCE;}
        if(reordered)std::swap(fixture.objects[3],fixture.objects[4]);
        check(device->SetDataFormat(&fixture.format)==DI_OK,"SDK-compatible or native custom format accepted");
        check(device->Acquire()==DI_OK,"SDK descriptor acquisition");
        DIMOUSESTATE state{};
        check(device->GetDeviceState(sizeof(state),&state)==DI_OK,"SDK descriptor read");
        check(inner.stateCalls==(reordered?1u:0u),reordered?
              "ambiguous wildcard enumeration order remains native":"standard anonymous button descriptors must participate in the Raw path");
    } else if (std::strcmp(mode, "format") == 0) {
        fixture.objects[0].dwOfs = 4;
        device->SetDataFormat(&fixture.format);
        device->Acquire();
        DIMOUSESTATE state{};
        device->GetDeviceState(sizeof(state), &state);
        check(inner.stateCalls == 1,
              "custom duplicate/reordered axis offsets require native passthrough");
    } else if (std::strcmp(mode, "buffered") == 0) {
        check(device->SetDataFormat(&fixture.format) == DI_OK, "format");
        DIPROPDWORD p{};
        p.diph.dwSize = sizeof(p);
        p.diph.dwHeaderSize = sizeof(p.diph);
        p.diph.dwHow = DIPH_DEVICE;
        p.dwData = 32;
        check(device->SetProperty(DIPROP_BUFFERSIZE, &p.diph) == DI_OK && inner.nativeBuffer == 32,
              "buffer capacity must reach original device");
        check(device->Acquire() == DI_OK && inner.acquireCalls == 1,
              "native buffered device really acquired");
        DWORD count = 3;
        DIDEVICEOBJECTDATA events[3]{};
        device->GetDeviceData(sizeof(events[0]), events, &count, DIGDD_PEEK);
        check(inner.dataCalls == 1, "buffered queue/PEEK must use original event stream");
    } else if (std::strcmp(mode, "failed_property") == 0) {
        device->SetDataFormat(&fixture.format);
        DIPROPDWORD p{};
        p.diph.dwSize = sizeof(p);
        p.diph.dwHeaderSize = sizeof(p.diph);
        p.dwData = DIPROPAXISMODE_ABS;
        inner.propertyResult = DIERR_INVALIDPARAM;
        check(device->SetProperty(DIPROP_AXISMODE, &p.diph) == DIERR_INVALIDPARAM,
              "property failure");
        device->Acquire();
        DIMOUSESTATE state{};
        device->GetDeviceState(sizeof(state), &state);
        check(inner.stateCalls == 0, "failed property must not commit passthrough");
    } else if (std::strcmp(mode, "alias_lifetime") == 0) {
        void *id = nullptr;
        device->QueryInterface(IID_IUnknown, &id);
        device->Release();
        check(inner.unacquireCalls == 0,
              "tear-off destruction must not unacquire a surviving native alias");
        static_cast<IDirectInputDevice8A *>(id)->Release();
        return 0;
    } else if (std::strcmp(mode, "acquired_format") == 0) {
        device->SetDataFormat(&fixture.format);
        device->Acquire();
        check(device->SetDataFormat(&fixture.format) == DIERR_ACQUIRED,
              "format change rejected while raw-acquired");
    } else if (std::strcmp(mode, "format_details") == 0) {
        device->Release();
        for (unsigned mutation = 0; mutation < 8; ++mutation) {
            MouseFormatFixture f;
            TestDirectInput original;
            auto *d = new RawMouseDevice(&original, false);
            switch (mutation) {
            case 0:
                f.objects[0].dwType = DIDFT_BUTTON | DIDFT_ANYINSTANCE;
                break;
            case 1:
                f.objects[1].pguid = &GUID_XAxis;
                break;
            case 2:
                f.objects[2].dwFlags = 1;
                break;
            case 3:
                f.format.dwFlags = 0;
                break;
            case 4:
                f.format.dwObjSize = 1;
                break;
            case 5:
                f.objects[3].dwOfs = 0;
                break;
            case 6:
                f.format.dwNumObjs = 6;
                break;
            case 7:
                f.objects[3].dwType = DIDFT_BUTTON | (1u << 8);
                break;
            }
            d->SetDataFormat(&f.format);
            d->Acquire();
            DIMOUSESTATE sample{};
            d->GetDeviceState(sizeof(sample), &sample);
            check(original.stateCalls == 1, "unsupported descriptor must use native path");
            d->Release();
        }
        return 0;
    } else if (std::strcmp(mode, "failed_format") == 0) {
        device->SetDataFormat(&fixture.format);
        fixture.objects[0].dwOfs = 4;
        inner.formatResult = DIERR_INVALIDPARAM;
        check(FAILED(device->SetDataFormat(&fixture.format)), "native format failure");
        device->Acquire();
        DIMOUSESTATE sample{};
        device->GetDeviceState(sizeof(sample), &sample);
        check(inner.stateCalls == 0, "failed format preserves raw epoch");
    } else if (std::strcmp(mode, "failed_buffer") == 0) {
        device->SetDataFormat(&fixture.format);
        DIPROPDWORD prop{};
        prop.diph = {sizeof(prop), sizeof(prop.diph), 0, DIPH_DEVICE};
        prop.dwData = 32;
        inner.propertyResult = DIERR_INVALIDPARAM;
        check(FAILED(device->SetProperty(DIPROP_BUFFERSIZE, &prop.diph)),
              "buffer property failure");
        device->Acquire();
        check(inner.acquireCalls == 0, "failed native capacity must not hand over");
    } else if (std::strcmp(mode, "focus_acquire") == 0) {
        device->SetDataFormat(&fixture.format);
        device->SetCooperativeLevel(reinterpret_cast<HWND>(2), DISCL_FOREGROUND);
        check(FAILED(device->Acquire()),
              "raw foreground acquisition cannot succeed on another window");
    } else if (std::strcmp(mode, "focus_epoch") == 0) {
        device->SetDataFormat(&fixture.format);
        check(device->Acquire() == DI_OK, "initial Raw acquisition");
        rawmouse::AccumulateMouse(RAWMOUSE{});
        rawmouse::FlushFocusEpoch();
        DIMOUSESTATE sample{};
        check(device->GetDeviceState(sizeof(sample), &sample) == DIERR_INPUTLOST,
              "focus excursion invalidates acquisition even after return");
        check(device->Acquire() == DI_OK, "reacquire after focus epoch");
    } else if (!std::strcmp(mode, "focus_event_reacquire") ||
               !std::strcmp(mode, "focus_event_reuse")) {
        const bool reuse = !std::strcmp(mode, "focus_event_reuse");
        HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        check(event && device->SetEventNotification(event) == DI_OK &&
                  device->SetDataFormat(&fixture.format) == DI_OK && device->Acquire() == DI_OK,
              "registered subscriber acquired before a focus excursion");
        // Pause after publishing the new epoch but before taking the slot
        // lock to signal. Retire/reuse that subscription on the other thread.
        wakeSlotLock = &rawmouse::g_accumulators[0].lock;
        priorFocusEpoch = rawmouse::FocusEpoch();
        fake::beforeSrwLock = PauseBeforeFocusWake;
        std::atomic<bool> done{false};
        std::thread dispatcher([&] {
            focusDispatcher = true;
            rawmouse::FlushFocusEpoch(true);
            done = true;
        });
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (!notificationBoundary.load() && !done.load() &&
               std::chrono::steady_clock::now() < deadline) std::this_thread::yield();
        if (notificationBoundary.load()) {
            check(device->Poll() == DIERR_INPUTLOST, "published loss precedes notification");
            if (reuse) {
                device->Release();
                device = new RawMouseDevice(&inner, false);
                check(device->SetEventNotification(event) == DI_OK &&
                          device->SetDataFormat(&fixture.format) == DI_OK, "replacement subscription");
            }
            check(device->Acquire() == DI_OK, "new acquisition wins race against old wake");
        }
        resumeNotification = true;
        dispatcher.join();
        fake::beforeSrwLock = nullptr;
        check(notificationBoundary && WaitForSingleObject(event, 0) != WAIT_OBJECT_0,
              "a focus callback in flight cannot signal a fresh or reused acquisition");
        rawmouse::FlushFocusEpoch(true);
        check(WaitForSingleObject(event, 0) == WAIT_OBJECT_0,
              "the next real loss wakes the new acquisition");
        device->Unacquire();
        device->SetEventNotification(nullptr);
        check(CloseHandle(event), "close after notification detached");
    } else if (!std::strcmp(mode, "focus_event") || !std::strcmp(mode, "focus_event_optout")) {
        const bool observeLoss = !std::strcmp(mode, "focus_event");
        mif::Settings options;
        options.fixAltTab = observeLoss;
        mif::PublishSettings(options);
        TestDirectInput peer;
        auto* idle = new RawMouseDevice(&peer, false);
        HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HANDLE idleEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        check(event && idleEvent && device->SetEventNotification(event) == DI_OK &&
                  idle->SetEventNotification(idleEvent) == DI_OK, "register per-device events");
        check(device->SetDataFormat(&fixture.format) == DI_OK && device->Acquire() == DI_OK,
              "only the first device is acquired");
        const auto originalCount = fake::signalCount;
        rawmouse::Reset(0); // An intentional accumulator reset is not acquisition loss.
        check(fake::signalCount == originalCount, "intentional reset does not notify focus loss");
        rawmouse::FlushFocusEpoch(true);
        check((WaitForSingleObject(event, 0) == WAIT_OBJECT_0) == observeLoss &&
                  WaitForSingleObject(idleEvent, 0) != WAIT_OBJECT_0,
              "real focus loss wakes only an acquired subscriber with focus handling enabled");
        rawmouse::FlushFocusEpoch(true);
        check(fake::signalCount == originalCount + (observeLoss ? 1u : 0u),
              "multiple foreground callbacks do not signal one lost acquisition twice");
        check(device->Poll() == (observeLoss ? DIERR_INPUTLOST : DI_NOEFFECT),
              "a notified caller can observe loss without waiting for mouse input");
        if (observeLoss) {
            check(device->Acquire() == DI_OK, "explicitly reacquire");
            rawmouse::FlushFocusEpoch(true);
            check(fake::signalCount == originalCount + 2, "a new acquisition rearms loss reporting");
        }
        const auto beforeRelease = fake::signalCount;
        device->Unacquire();
        device->SetEventNotification(nullptr);
        idle->SetEventNotification(nullptr);
        idle->Release();
        check(fake::signalCount == beforeRelease && CloseHandle(event) && CloseHandle(idleEvent),
              "deliberate unacquire/detach does not signal");
    } else if (!std::strncmp(mode, "handoff_denied_", 15)) {
        const char* operation = mode + 15;
        check(device->SetDataFormat(&fixture.format) == DI_OK && device->Acquire() == DI_OK,
              "application acquired the raw mouse");
        rawmouse::g_captureFault = true;
        inner.acquireResult = DIERR_OTHERAPPHASPRIO;
        inner.stateResult = inner.dataResult = inner.pollResult = DIERR_NOTACQUIRED;
        DIMOUSESTATE sample{};
        DIDEVICEOBJECTDATA event{};
        DWORD count = 1;
        const auto observe = [&] {
            if (!std::strcmp(operation, "state"))
                return device->GetDeviceState(sizeof(sample), &sample);
            if (!std::strcmp(operation, "data"))
                return device->GetDeviceData(sizeof(event), &event, &count, 0);
            return device->Poll();
        };
        check(observe() == DIERR_INPUTLOST && inner.acquireCalls == 1 &&
                  inner.stateCalls + inner.dataCalls + inner.pollCalls == 0 && count == 1,
              "failure to transfer an actual acquisition is reported once as lost input");
        check(observe() == DIERR_NOTACQUIRED && inner.acquireCalls == 1 &&
                  inner.stateCalls + inner.dataCalls + inner.pollCalls == 1,
              "subsequent observation uses the original device without retrying Acquire");
        check(device->Acquire() == DIERR_OTHERAPPHASPRIO && inner.acquireCalls == 2,
              "explicit reacquire returns the native priority error");
        inner.acquireResult = DI_OK;
        check(device->Acquire() == DI_OK && inner.acquireCalls == 3,
              "a later explicit reacquire can succeed");
    } else if (!std::strcmp(mode, "handoff_stable_alias") ||
               !std::strcmp(mode, "handoff_stable_fault")) {
        check(device->SetCooperativeLevel(reinterpret_cast<HWND>(1), DISCL_FOREGROUND) == DI_OK &&
                  device->SetDataFormat(&fixture.format) == DI_OK && device->Acquire() == DI_OK,
              "start with a live foreground registration");
        const unsigned focusEpoch = rawmouse::FocusEpoch();
        if (!std::strcmp(mode, "handoff_stable_alias")) {
            void* alias = nullptr;
            check(device->QueryInterface(IID_IUnknown, &alias) == S_OK && alias == &inner,
                  "unrevoked acquisition returns its native alias");
            static_cast<IUnknown*>(alias)->Release();
        } else {
            const auto stream = rawmouse::g_stream.load();
            std::thread worker([stream] { rawmouse::FaultStreamIfCurrent(stream); });
            const HRESULT racingPoll = device->Poll();
            worker.join();
            check(racingPoll == DI_OK || racingPoll == DI_NOEFFECT,
                  "a fault racing a focused read does not create focus loss");
            check(device->Poll() == DI_OK && inner.pollCalls > 0,
                  "permanent capture failure forwards subsequent poll to native");
        }
        check(inner.acquireCalls == 1 && rawmouse::g_receivingMask.load() == 0 &&
                  rawmouse::FocusEpoch() == focusEpoch,
              "retiring the last registration alone transfers the live acquisition exactly once");
    } else if (!std::strncmp(mode, "handoff_focus_", 14)) {
        const char* operation = mode + 14;
        const bool optedOut = !std::strcmp(operation, "optout");
        const bool foregroundChanged = !std::strcmp(operation, "window");
        if (optedOut) {
            mif::Settings settings;
            settings.fixAltTab = false;
            mif::PublishSettings(settings);
        }
        check(device->SetCooperativeLevel(reinterpret_cast<HWND>(1), DISCL_FOREGROUND) == DI_OK &&
                  device->SetDataFormat(&fixture.format) == DI_OK && device->Acquire() == DI_OK,
              "start with an acquired foreground raw mouse");
        if (foregroundChanged)
            fake::foregroundWindow = reinterpret_cast<HWND>(2); // No focus callback yet.
        else
            rawmouse::FlushFocusEpoch(true); // Focus left and returned between game calls.
        if (!std::strcmp(operation, "alias") || optedOut || foregroundChanged) {
            void* alias = nullptr;
            check(device->QueryInterface(IID_IUnknown, &alias) == S_OK && alias == &inner,
                  "native alias still returns its controlling IUnknown");
            static_cast<IUnknown*>(alias)->Release();
        } else {
            rawmouse::g_captureFault = true;
            DIMOUSESTATE sample{};
            DIDEVICEOBJECTDATA event{};
            DWORD count = 1;
            HRESULT result;
            if (!std::strcmp(operation, "state"))
                result = device->GetDeviceState(sizeof(sample), &sample);
            else if (!std::strcmp(operation, "data"))
                result = device->GetDeviceData(sizeof(event), &event, &count, 0);
            else if (!std::strcmp(operation, "poll"))
                result = device->Poll();
            else
                return 2;
            check(result == DIERR_INPUTLOST && inner.stateCalls == 0 &&
                      inner.dataCalls == 0 && inner.pollCalls == 0,
                  "capture fallback cannot consume an unobserved focus loss");
        }
        check(inner.acquireCalls == (optedOut ? 1u : 0u),
              "only an unrevoked acquisition transfers to native on handover");
        fake::foregroundWindow = reinterpret_cast<HWND>(1);
        check(device->Acquire() == DI_OK && inner.acquireCalls == (optedOut ? 2u : 1u),
              "explicit reacquisition delegates exactly once");
    } else if (std::strcmp(mode, "native_failure") == 0) {
        void *alias = nullptr;
        device->QueryInterface(IID_IUnknown, &alias);
        static_cast<IUnknown *>(alias)->Release();
        inner.acquireResult = DIERR_INPUTLOST;
        check(device->Acquire() == DIERR_INPUTLOST, "failed native Acquire HRESULT");
        inner.acquireResult = DI_OK;
        check(device->Acquire() == DI_OK, "native reacquire");
        inner.unacquireResult = DIERR_INPUTLOST;
        check(device->Unacquire() == DIERR_INPUTLOST, "failed native Unacquire HRESULT");
        inner.formatResult=DIERR_ACQUIRED;
        check(device->SetDataFormat(&fixture.format) == DIERR_ACQUIRED,
              "native format HRESULT after failed Unacquire is preserved");
    } else if (std::strcmp(mode, "native_flags") == 0) {
        void *alias = nullptr;
        device->QueryInterface(IID_IUnknown, &alias);
        static_cast<IUnknown *>(alias)->Release();
        inner.dataResult = DI_BUFFEROVERFLOW;
        DWORD count = 1;
        DIDEVICEOBJECTDATA event{};
        check(device->GetDeviceData(sizeof(event), &event, &count, DIGDD_PEEK) ==
                      DI_BUFFEROVERFLOW &&
                  inner.lastDataFlags == DIGDD_PEEK,
              "native buffered HRESULT and flags unchanged");
    } else if (std::strcmp(mode, "caps_fallback") == 0) {
        MouseFormatFixture f(true);
        inner.buttonCount = 8;
        device->SetDataFormat(&f.format);
        device->Acquire();
        DIMOUSESTATE2 sample{};
        device->GetDeviceState(sizeof(sample), &sample);
        check(inner.stateCalls == 1, "unsupported physical buttons use native device");
    } else if (std::strcmp(mode, "unaligned_mouse") == 0 ||
               std::strcmp(mode, "unaligned_mouse2") == 0) {
        const bool extended = std::strcmp(mode, "unaligned_mouse2") == 0;
        const MouseFormatFixture format(extended);
        check(device->SetDataFormat(&format.format) == DI_OK && device->Acquire() == DI_OK,
              "standard format acquires Raw Input");
        RAWMOUSE report{};
        report.lLastX = 7;
        report.lLastY = -9;
        report.usButtonFlags = RI_MOUSE_WHEEL | RI_MOUSE_LEFT_BUTTON_DOWN |
                               RI_MOUSE_BUTTON_5_DOWN;
        report.usButtonData = 120;
        rawmouse::AccumulateMouse(report);
        alignas(DIMOUSESTATE2) BYTE output[sizeof(DIMOUSESTATE2) + 2];
        std::memset(output, 0x5a, sizeof(output));
        const DWORD size = extended ? 20u : 16u;
        check(device->GetDeviceState(size, output + 1) == DI_OK && inner.stateCalls == 0,
              "Raw read accepts byte-aligned storage for the requested format");
        const BYTE expected[] = {7, 0, 0, 0, 0xf7, 0xff, 0xff, 0xff, 120, 0, 0, 0,
                                 0x80, 0, 0, 0, 0x80, 0, 0, 0};
        check(std::memcmp(output + 1, expected, size) == 0,
              "exact axis and button bytes in DirectInput state");
        check(output[0] == 0x5a && output[size+1] == 0x5a,
              "unaligned read preserves both guard bytes");
    } else if (std::strcmp(mode, "refused_registration") == 0 ||
               std::strcmp(mode, "refused_registration_no_fallback") == 0) {
        const bool fallback = std::strcmp(mode, "refused_registration") == 0;
        mif::Settings settings;
        settings.safeFallback = fallback;
        mif::PublishSettings(settings);
        check(device->SetDataFormat(&fixture.format) == DI_OK, "standard format accepted");
        fake::rawQueryFailure = true;
        inner.acquireResult = DIERR_OTHERAPPHASPRIO;
        check(device->Acquire() == (fallback ? DIERR_OTHERAPPHASPRIO : DIERR_INPUTLOST),
              "unverified registration cannot report successful Raw acquisition");
        check(inner.acquireCalls == (fallback ? 1u : 0u),
              "fallback returns one native Acquire result and is controlled by SafeFallback");
        check(rawmouse::g_receivingMask.load() == 0,
              "unverified registration leaves no Raw receiving slot");
        fake::rawQueryFailure = false;
        if (!fallback) {
            check(device->Acquire() == DI_OK && inner.acquireCalls == 0,
                  "a fresh verified registration recovers an inactive candidate");
        }
    } else if (std::strcmp(mode, "fallback_disabled") == 0) {
        mif::Settings settings;
        settings.safeFallback = false;
        mif::PublishSettings(settings);
        fixture.objects[0].dwOfs = 4;
        check(device->SetDataFormat(&fixture.format) == DIERR_UNSUPPORTED,
              "safe fallback toggle rejects unsupported custom layout");
    } else if (!std::strcmp(mode,"capture_loss_camera")) {
        check(device->SetDataFormat(&fixture.format)==DI_OK&&device->Acquire()==DI_OK,"acquire before terminal capture failure");
        rawmouse::g_captureFault=true;
        DIMOUSESTATE sample{};
        check(device->GetDeviceState(sizeof(sample),&sample)==DIERR_INPUTLOST,"disabled native fallback preserves input-lost HRESULT");
        check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,"terminal Raw loss suspends camera independently of native fallback policy");
    } else if (std::strcmp(mode, "slots") == 0 || !std::strcmp(mode,"slots_camera")) {
        std::vector<RawMouseDevice *> devices;
        for (int i = 0; i < 12; ++i)
            devices.push_back(new RawMouseDevice(&inner, false));
        for (auto *d : devices) {
            d->SetDataFormat(&fixture.format);
            d->Acquire();
            d->Release();
        }
        check(inner.acquireCalls >= 5, "slot exhaustion uses original device");
        if(!std::strcmp(mode,"slots_camera"))check(mif::CurrentSensitivityState()==mif::SensitivityState::Suspended,
            "capacity fallback announces the known native path to the camera owner");
    } else if (std::strcmp(mode, "proxy_threads") == 0) {
        device->SetDataFormat(&fixture.format);
        device->Acquire();
        std::thread one([&] {
            for (unsigned i = 0; i < 2000; ++i) {
                DIMOUSESTATE s{};
                device->GetDeviceState(sizeof(s), &s);
            }
        });
        std::thread two([&] {
            for (unsigned i = 0; i < 2000; ++i) {
                device->Unacquire();
                device->Acquire();
            }
        });
        one.join();
        two.join();
    } else
        return 2;
    device->Release();
    std::printf("PASS: DirectInput contract %s\n", mode);
}
