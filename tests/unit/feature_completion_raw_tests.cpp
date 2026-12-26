#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "raw_capture_fixture.h"
static bool foreignDuringPreparation=false;
static HWND ObserveForeground();
static bool conflictAtConfirmation=false;
static UINT ObserveRegistration(RAWINPUTDEVICE*,UINT*,UINT);
#define GetForegroundWindow ObserveForeground
#define GetRegisteredRawInputDevices ObserveRegistration
#include "../../src/raw_input.cpp"
#undef GetForegroundWindow
#undef GetRegisteredRawInputDevices
static UINT ObserveRegistration(RAWINPUTDEVICE* devices,UINT* count,UINT size) {
    if(conflictAtConfirmation&&devices&&fake::rawOwner){
        conflictAtConfirmation=false;
        const auto requested=fake::rawFlags;
        fake::rawFlags^=RIDEV_NOLEGACY;
        const auto result=GetRegisteredRawInputDevices(devices,count,size);
        fake::rawFlags=requested; // Foreign writer switches again after the observed conflict.
        return result;
    }
    return GetRegisteredRawInputDevices(devices,count,size);
}
static HWND ObserveForeground() {
    if(foreignDuringPreparation){
        foreignDuringPreparation=false;
        fake::rawOwner=reinterpret_cast<HWND>(77);
        fake::rawFlags=RIDEV_INPUTSINK;
    }
    return GetForegroundWindow();
}

namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}

void Initialize() {}
LONGLONG MicrosSince(LONGLONG, LONGLONG* now) { *now = 1; return 0; }
}

namespace legacy {
HWND TargetWindow() { return nullptr; }
void TrackCursor() {}
void PostButtons(USHORT, LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
}

namespace {
void Check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int Acquire() {
    const int slot = rawmouse::AcquireSlot();
    Check(slot >= 0 && rawmouse::SetConsumerEnabled(slot, true), "verified Raw lease enables reserved slot");
    return slot;
}

MouseSample Read(int slot) {
    MouseSample sample;
    rawmouse::Take(slot, &sample);
    return sample;
}

RAWMOUSE Report(LONG x, LONG y, USHORT buttons = 0) {
    RAWMOUSE report{};
    report.lLastX = x;
    report.lLastY = y;
    report.usButtonFlags = buttons;
    return report;
}

void Emit(LONG x, LONG y, USHORT buttons = 0, std::uintptr_t device = 17) {
    rawmouse::AccumulateMouse(Report(x, y, buttons), reinterpret_cast<HANDLE>(device));
}

int changingSlot = rawmouse::kInvalidSlot;
SRWLOCK* firstPeerLock = nullptr;

void FlushCopiedFocus() { rawmouse::FlushFocusEpoch(true); }
void FocusAndPress() {
    rawmouse::FlushFocusEpoch(true);
    Emit(0, 0, RI_MOUSE_RIGHT_BUTTON_DOWN, 17);
}

void ResetChangingSlot() { rawmouse::Reset(changingSlot); }

void ResetDuringFirstPublication(SRWLOCK* lock) {
    if (lock != firstPeerLock) return;
    fake::beforeSrwRelease = nullptr;
    std::thread reset(&ResetChangingSlot);
    reset.join();
}

void CutOverStream() {
    std::thread lifecycle([] {
        Check(!!(rawmouse::g_receivingMask.load() & (1u << changingSlot)), "old stream is active at copy");
        rawmouse::SetConsumerEnabled(changingSlot, false);
        Check(rawmouse::SetConsumerEnabled(changingSlot, true), "fresh stream reopens across copy");
    });
    lifecycle.join();
}

void LoadIndividualPacket() {
    fake::rawReadable = true;
    fake::rawPacket.header.dwType = RIM_TYPEMOUSE;
    fake::rawPacket.header.dwSize = sizeof(RAWINPUT);
    fake::rawPacket.header.hDevice = reinterpret_cast<HANDLE>(17);
    fake::rawPacket.data.mouse = Report(3, -7, RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_WHEEL);
    fake::rawPacket.data.mouse.usButtonData = 120;
}

void LoadBatch(unsigned count) {
    constexpr unsigned size = 40;
    constexpr unsigned device = 17;
    boundary::rawBuffer.assign(count * size, 0);
    boundary::rawBufferCount = count;
    for (unsigned index = 0; index < count; ++index) {
        auto* packet = boundary::rawBuffer.data() + index * size;
        const LONG x = 3, y = -7;
        const USHORT flags = index == 0 ? RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_WHEEL : RI_MOUSE_LEFT_BUTTON_UP;
        const SHORT wheel = 120;
        std::memcpy(packet + 4, &size, 4);
        std::memcpy(packet + 8, &device, 4);
        std::memcpy(packet + 20, &flags, 2);
        std::memcpy(packet + 22, &wheel, 2);
        std::memcpy(packet + 28, &x, 4);
        std::memcpy(packet + 32, &y, 4);
    }
}

// Input generated over another process can still be queued when the game
// regains focus. The OS generation code must survive copying and batching.
void BackgroundGenerationCases(const char* name) {
    const int first = Acquire(), second = Acquire();
    Emit(0, 0, RI_MOUSE_RIGHT_BUTTON_DOWN, 17);
    Read(first); Read(second);
    const bool buffered = std::strstr(name, "buffer") != nullptr;
    if (!buffered) {
        LoadIndividualPacket();
        fake::rawPacket.header.hDevice = reinterpret_cast<HANDLE>(18);
        const bool headerOnly = std::strstr(name, "header") != nullptr;
        fake::rawPacket.header.wParam = headerOnly ? RIM_INPUTSINK : RIM_INPUT;
        const WPARAM messageCode = headerOnly ? RIM_INPUT : RIM_INPUTSINK;
        rawmouse::RawInputWndProc(fake::rawOwner, WM_INPUT, messageCode, 0);
        Check(fake::defaultRawCalls == (headerOnly ? 1u : 0u), "Win32 default cleanup follows the WM_INPUT envelope");
        fake::rawPacket.data.mouse = Report(11, -15);
        fake::rawPacket.header.wParam = RIM_INPUT;
        rawmouse::RawInputWndProc(fake::rawOwner, WM_INPUT, RIM_INPUT, 0);
    } else {
        const bool wow = std::strstr(name, "wow64") != nullptr;
        const unsigned header = wow ? 24 : 16, size = header + 24;
        boundary::rawBuffer.assign(3 * size, 0);
        boundary::rawBufferCount = 3;
        for (unsigned i = 0; i < 3; ++i) {
            auto* p = boundary::rawBuffer.data() + i * size;
            const unsigned device = 18 + i;
            const LONG x = i == 0 ? 7 : (i == 1 ? 50 : 4), y = i == 0 ? -9 : (i == 1 ? -50 : -6);
            const USHORT flags = i == 1 ? RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_WHEEL : 0u;
            const SHORT wheel = 120;
            std::memcpy(p + 4, &size, 4); std::memcpy(p + 8, &device, 4);
            // Native x86 header WPARAM is at byte 12; WOW64 bulk uses the
            // native 64-bit header, where this WPARAM starts at byte 16.
            p[wow ? 16 : 12] = static_cast<BYTE>(i == 1 ? RIM_INPUTSINK : RIM_INPUT);
            std::memcpy(p + header + 4, &flags, 2); std::memcpy(p + header + 6, &wheel, 2);
            std::memcpy(p + header + 12, &x, 4); std::memcpy(p + header + 16, &y, 4);
        }
        rawmouse::g_wow64 = wow;
        rawmouse::ReadBufferedBatch();
    }
    for (const int slot : {first, second}) {
        const auto sample = Read(slot);
        Check(sample.x == 11 && sample.y == -15 && sample.wheel == 0 && sample.buttons == 2,
              "delayed background click, wheel and movement cannot leak into either foreground consumer");
        rawmouse::ReleaseSlot(slot);
    }
}

void QueryCases(const char* name) {
    const int slot = rawmouse::AcquireSlot();
    if (!std::strcmp(name, "query_failure")) fake::rawQueryFailure = true;
    if (!std::strcmp(name, "apply_failure")) fake::registrationFailure = true;
    if (!std::strcmp(name, "active_query_failure")) {
        Check(rawmouse::SetConsumerEnabled(slot, true), "peer starts with verified registration");
        Emit(7, -3, RI_MOUSE_LEFT_BUTTON_DOWN);
        fake::rawQueryFailure = true;
        const int later = rawmouse::AcquireSlot();
        Check(!rawmouse::SetConsumerEnabled(later, true) && rawmouse::CaptureStopped(), "unknown active lease withdraws capture from existing peer");
        Check(Read(slot).x == 0 && Read(slot).buttons == 0, "unverified stream cannot expose old movement or held state");
        rawmouse::ReleaseSlot(later);
    } else {
        // Force an authoritative absence for the write-failure test, even
        // against the earlier implementation that registers during startup.
        if (fake::registrationFailure) fake::rawOwner = nullptr;
        Check(!rawmouse::SetConsumerEnabled(slot, true), "failed registration proof leaves receiver disabled");
        Emit(5, -11);
        Check(Read(slot).x == 0 && !rawmouse::CaptureStopped(), "failed first enable has no delivery or permanent fault");
    }
    fake::rawQueryFailure = false;
    fake::registrationFailure = false;
    rawmouse::ReleaseSlot(slot);
}

void GapCases(const char* name) {
    const int slot = Acquire();
    if (!std::strcmp(name, "gap_release")) {
        Emit(2, -3, RI_MOUSE_LEFT_BUTTON_DOWN);
        rawmouse::SetConsumerEnabled(slot, false);
        Check(rawmouse::SetConsumerEnabled(slot, true), "re-enable after blind release");
        Emit(11, -13);
        const auto sample = Read(slot);
        Check(sample.x == 11 && sample.y == -13 && sample.buttons == 0, "blind release cannot carry held state, latch or backlog across idle");
    } else if (!std::strcmp(name, "gap_unplug")) {
        for (std::uintptr_t id = 1; id <= 64; ++id)
            Emit(0, 0, RI_MOUSE_LEFT_BUTTON_DOWN, id);
        rawmouse::SetConsumerEnabled(slot, false);
        Check(rawmouse::SetConsumerEnabled(slot, true), "re-enable after blind unplug");
        rawmouse::RawInputWndProc(fake::rawOwner, WM_INPUT_DEVICE_CHANGE, GIDC_REMOVAL, 12);
        Emit(11, -13, 0, 65);
        const auto sample = Read(slot);
        Check(sample.x == 11 && sample.y == -13 && sample.buttons == 0, "new source fits after blind unplug and stale removal");
    } else {
        auto absolute = Report(1000, 1000, RI_MOUSE_LEFT_BUTTON_DOWN);
        absolute.usFlags = MOUSE_MOVE_ABSOLUTE;
        const auto device = reinterpret_cast<HANDLE>(17);
        rawmouse::AccumulateMouse(absolute, device);
        rawmouse::SetConsumerEnabled(slot, false);
        Check(rawmouse::SetConsumerEnabled(slot, true), "re-enable after absolute device replacement");
        absolute.lLastX = 60000;
        absolute.lLastY = 60000;
        absolute.usButtonFlags = 0;
        rawmouse::AccumulateMouse(absolute, device);
        const auto sample = Read(slot);
        Check(sample.x == 0 && sample.y == 0 && sample.buttons == 0, "reused device starts a new absolute baseline");
    }
    rawmouse::ReleaseSlot(slot);
}

void ResumeLease(const char* name) {
    const int slot = Acquire();
    const HWND window = fake::rawOwner;
    const auto flags = fake::rawFlags;
    const auto initialWrites = fake::rawRegisterCalls;
    Emit(5, -13, RI_MOUSE_LEFT_BUTTON_DOWN);
    if (!std::strcmp(name, "overlay_pause")) {
        fake::ntdllAvailable = true;
        boundary::driverOverlay = true;
        fake::rawOwner = reinterpret_cast<HWND>(90);
        rawmouse::EnsureRegistration(window);
        const int pending = rawmouse::AcquireSlot();
        Check(!rawmouse::SetConsumerEnabled(pending, true) && !rawmouse::CaptureStopped(),
              "known overlay pauses peers without admitting new consumer");
        MouseSample sample;
        Check(!rawmouse::Take(slot, &sample) && sample.x == 0 && sample.buttons == 0,
              "old peer cannot read held state or movement during overlay ownership");
        rawmouse::ReleaseSlot(pending);
        Check(fake::rawOwner == reinterpret_cast<HWND>(90) && fake::rawRegisterCalls == initialWrites,
              "pause performs no registration writes");
        fake::rawOwner = window;
        fake::rawFlags = flags;
        rawmouse::EnsureRegistration(window);
        Check(fake::rawRegisterCalls == initialWrites, "existing exact tuple resumes without renewal");
    } else if (!std::strcmp(name, "idle_removal_failure")) {
        fake::registrationFailure = true;
        Check(rawmouse::SetConsumerEnabled(slot, false) && fake::rawOwner == window,
              "failed removal still disables slot");
        MouseSample sample;
        Check(!rawmouse::Take(slot, &sample), "idle with an unresolved exact tuple has no stream");
        fake::registrationFailure = false;
        Check(rawmouse::SetConsumerEnabled(slot, true) && fake::rawRegisterCalls == initialWrites + 1,
              "exact tuple revalidation can reopen after an idle removal failure");
    } else {
        fake::rawOwner = nullptr;
        rawmouse::EnsureRegistration(window);
        Check(fake::rawOwner == window && fake::rawRegisterCalls == initialWrites + 1,
              "confirmed absence allows a fresh registration");
    }
    Emit(7, -11);
    const auto resumed = Read(slot);
    Check(resumed.x == 7 && resumed.y == -11 && resumed.buttons == 0,
          "reopened observation starts with only fresh movement and no stale held state");
    rawmouse::ReleaseSlot(slot);
}

void CopyAdmission(const char* name) {
    const bool individual = !std::strcmp(name, "pre_data_stamp");
    const bool retry = !std::strcmp(name, "buffer_retry_stamp");
    const bool midBatch = !std::strcmp(name, "mid_buffer_reset");
    const int peer = Acquire();
    changingSlot = Acquire();
    HANDLE peerEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE slotEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Check(rawmouse::SetNotificationEvent(peer, peerEvent) && rawmouse::SetNotificationEvent(changingSlot, slotEvent), "install independent events");
    if (individual) {
        LoadIndividualPacket();
        fake::afterRawDataCopy = &ResetChangingSlot;
        rawmouse::ReadRawInput(nullptr);
        fake::afterRawDataCopy = nullptr;
    } else {
        LoadBatch(retry ? 200u : 2u);
        if (midBatch) {
            firstPeerLock = &rawmouse::g_accumulators[peer].lock;
            fake::beforeSrwRelease = &ResetDuringFirstPublication;
        } else if (retry) fake::onRawBufferCapacityFailure = &ResetChangingSlot;
        else fake::afterRawBufferCopy = &ResetChangingSlot;
        rawmouse::ReadBufferedBatch();
        fake::afterRawBufferCopy = fake::onRawBufferCapacityFailure = nullptr;
    }
    rawmouse::SignalNotification();
    const auto first = Read(peer);
    const auto second = Read(changingSlot);
    const LONG count = individual ? 1 : retry ? 200 : 2;
    Check(first.x == 3 * count && first.y == -7 * count && first.wheel == 120 && first.buttons == 1, "unchanged peer receives all copied movement, wheel and latch");
    Check(Read(peer).x == 0 && Read(peer).wheel == 0, "unchanged peer receives copied counts once");
    Check(WaitForSingleObject(peerEvent, 0) == WAIT_OBJECT_0, "unchanged peer notified");
    if (retry) {
        Check(second.x == 600 && second.y == -1400 && second.wheel == 120 && second.buttons == 1,
              "fresh stamp accepts reset slot on successful capacity retry");
    } else {
        Check(second.x == 0 && second.y == 0 && second.wheel == 0 && second.buttons == 0,
              "slot reset after API ownership rejects all data from that copy");
        Check(WaitForSingleObject(slotEvent, 0) != WAIT_OBJECT_0, "old copied packet cannot notify reset slot");
    }
    rawmouse::ReleaseSlot(peer);
    rawmouse::ReleaseSlot(changingSlot);
    CloseHandle(peerEvent);
    CloseHandle(slotEvent);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const char* name = argv[1];
    mif::Settings settings;
    settings.fixStuckButtons = false;
    if (!std::strncmp(name, "late_background_", 16)) {
        settings.fixAltTab = std::strstr(name, "poll_only") == nullptr;
        settings.fixStuckButtons = std::strstr(name, "optout") == nullptr;
    }
    if (!std::strncmp(name, "quit_peek_", 10)) {
        settings.bufferedInput = false; // Exercise the individual-message drain as well.
        mif::PublishSettings(settings);
        fake::quitAtPeekFilter = !std::strcmp(name, "quit_peek_input") ? WM_INPUT :
            (!std::strcmp(name, "quit_peek_device_change") ? WM_INPUT_DEVICE_CHANGE : WM_TIMER);
        fake::getMessageOverride = [](MSG* message) {
            if (++fake::messageCalls != 1) return 0; // A second wait would block on a real empty queue.
            *message = {};
            message->message = WM_INPUT;
            return 1;
        };
        Check(rawmouse::RawInputThread(nullptr) == 0 && !fake::quitAtPeekFilter,
              "capture worker received quit inside its selected filtered peek");
        Check(fake::messageCalls == 1 && fake::rawReads == 1,
              "filtered WM_QUIT ends the pump, without a bogus raw read or second wait");
        Check(fake::windowDestroys == 1 && fake::classUnregisters == 1,
              "filtered quit retires capture window and class");
        std::printf("PASS: %s\n", name);
        return 0;
    }
    mif::PublishSettings(settings);
    mif_test::RawCaptureFixture fixture;
    const bool foreignStartup = !std::strcmp(name, "startup_preserves_foreign");
    const bool nullStartup = !std::strcmp(name, "startup_preserves_null_target");
    if (foreignStartup || nullStartup) {
        fake::rawOwner = foreignStartup ? reinterpret_cast<HWND>(77) : nullptr;
        fake::rawFlags = foreignStartup ? RIDEV_INPUTSINK : 0;
        fake::rawNullTarget = nullStartup;
    }
    Check(fixture.Start(), "worker reaches Ready through production startup");
    if (foreignStartup || nullStartup) {
        Check(fake::rawRegisterCalls == 0 &&
            (foreignStartup ? fake::rawOwner == reinterpret_cast<HWND>(77) && fake::rawFlags == RIDEV_INPUTSINK : fake::rawNullTarget),
            "worker reaches Ready without replacing existing mouse registration");
        const int slot = rawmouse::AcquireSlot();
        Check(!rawmouse::SetConsumerEnabled(slot, true) && !rawmouse::CaptureStopped(), "foreign registration refuses local enable without poisoning Ready");
        rawmouse::ReleaseSlot(slot);
        fixture.Stop();
        Check(fake::rawRegisterCalls == 0, "unowned startup and teardown perform no mouse registration writes");
    } else if (!std::strcmp(name, "idle_preserves_owner")) {
        const int slot = rawmouse::AcquireSlot();
        fake::rawOwner = reinterpret_cast<HWND>(77);
        fake::rawFlags = RIDEV_INPUTSINK;
        Emit(2, -5);
        Check(Read(slot).x == 0 && rawmouse::g_receivingMask.load() == 0, "reserved slot does not receive input");
        rawmouse::ReleaseSlot(slot);
        fixture.Stop();
        Check(fake::rawRegisterCalls == 0 && fake::rawOwner == reinterpret_cast<HWND>(77), "idle does not write foreign registration");
    } else if (!std::strcmp(name,"foreign_after_unconfirmed_write")) {
        const int slot=rawmouse::AcquireSlot();
        conflictAtConfirmation=true;
        Check(!rawmouse::SetConsumerEnabled(slot,true),"post-write conflict rejects activation");
        Check(fake::rawOwner!=nullptr&&fake::rawRegisterCalls==1,
              "a known replacement invalidates an unconfirmed claim before later cleanup");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strcmp(name, "foreign_during_prepare")) {
        const int slot=rawmouse::AcquireSlot();
        const auto writes=fake::rawRegisterCalls;
        foreignDuringPreparation=true;
        Check(!rawmouse::SetConsumerEnabled(slot,true),"changed precondition aborts activation");
        Check(fake::rawOwner==reinterpret_cast<HWND>(77)&&fake::rawFlags==RIDEV_INPUTSINK&&
              fake::rawRegisterCalls==writes,"registration installed during preparation survives without a write");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strcmp(name, "notify_query_roundtrip")) {
        fake::omitRawNotifyFromQuery=true;
        const int slot=rawmouse::AcquireSlot();
        Check(rawmouse::SetConsumerEnabled(slot,true),"native query omitting DEVNOTIFY still verifies the installed lease");
        Check((fake::rawFlags&RIDEV_DEVNOTIFY)!=0,"hot-plug notification remains requested");
        const auto writes=fake::rawRegisterCalls;
        rawmouse::EnsureRegistration(rawmouse::g_registrationWindow.load());
        Check(fake::rawRegisterCalls==writes&&rawmouse::ConsumerActive(slot),"maintenance recognizes its observable tuple without a repeated registration");
        rawmouse::ReleaseSlot(slot);
        Check(!fake::rawOwner,"yield recognizes and removes only its observable lease");
    } else if (!std::strcmp(name, "foreign_takeover") || !std::strcmp(name,"foreign_notify_takeover")) {
        const int slot = Acquire();
        const HWND sameTarget = fake::rawOwner;
        const auto calls = fake::rawRegisterCalls;
        fake::rawFlags ^= !std::strcmp(name,"foreign_notify_takeover")?RIDEV_DEVNOTIFY:RIDEV_NOLEGACY;
        const auto changedFlags = fake::rawFlags;
        rawmouse::SetConsumerEnabled(slot, false);
        rawmouse::ReleaseSlot(slot);
        fixture.Stop();
        Check(fake::rawOwner == sameTarget && fake::rawFlags == changedFlags &&
            fake::rawRegisterCalls == calls, "same HWND with changed flags is foreign and preserved during yield/teardown");
    } else if (!std::strcmp(name, "large_table") || !std::strcmp(name, "growing_table")) {
        fake::rawOwner = nullptr;
        fake::extraRawDevices.assign(!std::strcmp(name, "large_table") ? 40u : 1u, {12, 3, 0, nullptr});
        if (!std::strcmp(name, "growing_table")) fake::rawGrowthOnRead.assign(40, {12, 4, 0, nullptr});
        const int slot = Acquire();
        Check(fake::rawOwner != nullptr && fake::extraRawDevices.size() >= 40,
            "larger and growing registration tables retain unrelated usages and admit the free mouse usage");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strcmp(name, "page_registration")) {
        fake::rawOwner = nullptr;
        fake::extraRawDevices.push_back({1, 0, RIDEV_PAGEONLY, reinterpret_cast<HWND>(77)});
        const int slot = rawmouse::AcquireSlot();
        Check(!rawmouse::SetConsumerEnabled(slot, true) && !fake::rawOwner, "generic-desktop page registration conservatively bars first enable");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strcmp(name, "overlay_pause") || !std::strcmp(name, "idle_removal_failure") ||
               !std::strcmp(name, "active_registration_absent")) {
        ResumeLease(name);
    } else if (std::strstr(name, "failure")) {
        QueryCases(name);
    } else if (!std::strncmp(name, "gap_", 4)) {
        GapCases(name);
    } else if (!std::strncmp(name, "late_background_", 16)) {
        const int slot = Acquire();
        Emit(0, 0, RI_MOUSE_RIGHT_BUTTON_DOWN, 17);
        Check(Read(slot).buttons == 2, "start physically held and consume its old latch");
        const bool newEpoch = std::strstr(name, "newer_press") != nullptr;
        const bool observed = std::strstr(name, "observed") != nullptr;
        const bool second = std::strstr(name, "other_held") != nullptr;
        if (observed) rawmouse::FlushFocusEpoch(true);
        if (second) { Emit(0,0,RI_MOUSE_RIGHT_BUTTON_DOWN,18); Read(slot); }
        if (newEpoch) fake::afterRawDataCopy = &FocusAndPress;
        LoadIndividualPacket();
        fake::rawPacket.data.mouse = Report(90, -77, RI_MOUSE_RIGHT_BUTTON_UP | RI_MOUSE_WHEEL);
        fake::rawPacket.data.mouse.usButtonData = 120;
        fake::rawPacket.header.wParam = RIM_INPUTSINK;
        rawmouse::RawInputWndProc(fake::rawOwner, WM_INPUT, RIM_INPUTSINK, 0);
        fake::afterRawDataCopy = nullptr;
        const bool laterDown = std::strstr(name, "ordered_press") != nullptr;
        if (laterDown) Emit(0, 0, RI_MOUSE_RIGHT_BUTTON_DOWN, 17);
        Emit(7, -11, 0, 17);
        const auto out = Read(slot);
        Check(out.buttons == (newEpoch || second || laterDown ? 2u : 0u), "honor release without harming a newer epoch or other device's held button");
        Check(out.wheel == 0 && out.x == 7 && out.y == -11, "do not replay background movement or wheel");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strncmp(name, "sink_", 5)) {
        BackgroundGenerationCases(name);
    } else if (!std::strcmp(name, "focus_copy_data") || !std::strcmp(name, "focus_copy_buffer")) {
        const int slot = Acquire();
        Emit(0, 0);
        const unsigned epoch = rawmouse::FocusEpoch();
        // Focus is lost and regained after a button-down has left the OS queue.
        // A later neutral packet must not import its held bit into the new epoch.
        if (!std::strcmp(name, "focus_copy_data")) {
            LoadIndividualPacket();
            fake::afterRawDataCopy = &FlushCopiedFocus;
            rawmouse::ReadRawInput(nullptr);
            fake::afterRawDataCopy = nullptr;
        } else {
            LoadBatch(1);
            fake::afterRawBufferCopy = &FlushCopiedFocus;
            rawmouse::ReadBufferedBatch();
            fake::afterRawBufferCopy = nullptr;
        }
        Check(rawmouse::FocusEpoch() != epoch, "test crossed a real focus boundary");
        Emit(9, -11);
        const auto sample = Read(slot);
        Check(sample.x == 9 && sample.y == -11 && sample.wheel == 0 && sample.buttons == 0,
              "old copy cannot seed physical held state across a focus boundary");
        rawmouse::ReleaseSlot(slot);
    } else if (!std::strcmp(name, "global_copy_gap")) {
        changingSlot = Acquire();
        LoadIndividualPacket();
        fake::afterRawDataCopy = &CutOverStream;
        rawmouse::ReadRawInput(nullptr);
        fake::afterRawDataCopy = nullptr;
        Emit(9, -11);
        const auto sample = Read(changingSlot);
        Check(sample.x == 9 && sample.y == -11 && sample.wheel == 0 && sample.buttons == 0,
              "report copied before global closure cannot seed reopened physical or slot state");
        rawmouse::ReleaseSlot(changingSlot);
    } else {
        CopyAdmission(name);
    }
    std::printf("PASS: %s\n", name);
}
