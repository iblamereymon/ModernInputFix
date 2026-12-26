#include "raw_input.h"

#include "clock.h"
#include "legacy_messages.h"
#include "raw_startup.h"
#include "logger.h"
#include "config.h"
#include "device_manager.h"
#include "raw_buffer.h"
#include "buffer_policy.h"
#include "sensitivity_fix.h"
#include <memory>
#include <new>
#include "cursor_fix.h"
#include "input_timing.h"
#include <atomic>
#include <cstring>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <algorithm>

namespace rawmouse {
namespace {

const wchar_t kWindowClassName[] = L"HighPollingRateFixRawInput";

// The window class the NVIDIA App overlay registers raw mouse input to while
// its in-game overlay is open. The name is a constant in nvspcap.dll, the
// part of the overlay that runs inside the game; the class is registered with
// the game's module handle, so the class name is the only thing that tells
// the window apart from any other in the process.
const wchar_t kDriverOverlayClassName[] =
    L"{F54CC444-0903-46F8-AF1E-105BE5E18F46}";
constexpr UINT_PTR kMaintenanceTimerId = 1;
constexpr UINT kMaintenanceTimerInterval = 1000;
constexpr UINT_PTR kFocusTimerId = 2;
constexpr UINT kFocusTimerInterval = 16;

// More than two DirectInput mouse consumers in one process has never been
// observed; the extra slots exist so that an unexpected one still gets real
// input instead of falling back.
constexpr int kMaxDevices = 8;

// A report and its consumer/lifecycle state share one short critical section.
// Each proxy owns an independent slot. No device objects are dereferenced here.
// SRW avoids a complex x86 multi-field CAS protocol and does not allocate.
#ifdef _MSC_VER
#pragma warning(push)
// Intentional cache-line alignment keeps independent consumers from false sharing.
#pragma warning(disable : 4324)
#endif
struct alignas(64) Accumulator {
    SRWLOCK lock = SRWLOCK_INIT;
    bool active = false;
    bool receiving = false;
    std::uint64_t epoch = 0; // Guarded by lock; admission must precede this boundary.
    LONGLONG x = 0, y = 0, wheel = 0, horizontalWheel = 0;
    ULONG deviceLatched[mif::PhysicalDevices::capacity]{};
    ULONG buttonsDown = 0, buttonsLatched = 0;
    HANDLE notification = nullptr;
    HANDLE retiredNotification = nullptr; // One bounded retry if CloseHandle itself fails.
    bool notificationPending = false;
    bool focusWakeArmed = false;
    unsigned acquiredFocusEpoch = 0; // Guarded by slot lock; rearmed only on acquisition.
    LONGLONG oldestCapture=0,newestCapture=0,oldestPublication=0;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
static_assert(alignof(Accumulator) == 64, "Preserve consumer cache-line alignment");
class SlotLock {
public:
    explicit SlotLock(Accumulator& slot) noexcept : lock_(slot.lock) {
        started_=mif::InputTimestamp();AcquireSRWLockExclusive(&lock_);
        if(started_)acquired_=mif::InputTimestamp();
    }
    ~SlotLock() {
        ReleaseSRWLockExclusive(&lock_);
        // The wait ended immediately after acquisition; histogram CAS work
        // belongs outside the protected input transaction.
        mif::RecordInputDuration(mif::LatencyMetric::AccumulatorLockWait,started_,acquired_);
    }
    SlotLock(const SlotLock&) = delete;
    SlotLock& operator=(const SlotLock&) = delete;
private:
    SRWLOCK& lock_;
    LONGLONG started_=0,acquired_=0;
};
// Take one stamp before each OS data copy. Under the consumer lock, reject
// reports older than that consumer's last lifecycle boundary. A copied batch
// carries the same admission for every report, even if another slot changes.
std::atomic<std::uint64_t> g_consumerEpoch{0};
static_assert(decltype(g_consumerEpoch)::is_always_lock_free,"Report admission requires lock-free 64-bit atomics");
std::atomic<bool> g_captureFault{false};
// Only the registration lock publishes this token. Odd values admit input;
// closing a lease advances the token before invalidating any consumer state.
std::atomic<std::uint64_t> g_stream{0};
struct AdmissionStamp {
    std::uint64_t epoch, stream;
};
bool LiveStream(std::uint64_t stream) noexcept { return (stream & 1u) != 0; }
AdmissionStamp StampAdmission() noexcept {
    return {g_consumerEpoch.load(std::memory_order_acquire),g_stream.load(std::memory_order_acquire)};
}
bool MatchesStream(std::uint64_t stream) noexcept {
    return LiveStream(stream) && g_stream.load(std::memory_order_acquire) == stream &&
           !g_captureFault.load(std::memory_order_acquire);
}
constexpr std::uint64_t kExhaustedEpoch = (std::numeric_limits<std::uint64_t>::max)();
void AdvanceEpoch(Accumulator& slot) noexcept {
    auto epoch = g_consumerEpoch.load(std::memory_order_relaxed);
    while (epoch != kExhaustedEpoch && !g_consumerEpoch.compare_exchange_weak(
        epoch, epoch + 1, std::memory_order_acq_rel, std::memory_order_relaxed)) {}
    slot.epoch = epoch == kExhaustedEpoch ? epoch : epoch + 1;
    // Never wrap into an old admission stamp. Exhaustion requests native
    // fallback and permanently stops admissions, with no allocation or retry list.
    if (slot.epoch == kExhaustedEpoch) g_captureFault.store(true,std::memory_order_release);
}
void ClearState(Accumulator& slot) noexcept {
    AdvanceEpoch(slot);
    slot.x = slot.y = slot.wheel = slot.horizontalWheel = 0;
    for(auto& bits:slot.deviceLatched) bits=0;
    slot.buttonsDown = slot.buttonsLatched = 0;
    slot.notificationPending = false;
    slot.oldestCapture=slot.newestCapture=slot.oldestPublication=0;
}
void AddCount(LONGLONG& total, LONG delta) noexcept {
    constexpr LONGLONG high = (std::numeric_limits<LONGLONG>::max)();
    constexpr LONGLONG low = (std::numeric_limits<LONGLONG>::min)();
    if (delta > 0 && total > high - delta) {
        total = high;
        mif::Record(mif::Event::AccumulatorOverflow);
    } else if (delta < 0 && total < low - delta) {
        total = low;
        mif::Record(mif::Event::AccumulatorOverflow);
    } else {
        total += delta;
    }
}
unsigned Magnitude(LONG value) noexcept {
    return value < 0 ? static_cast<unsigned>(-static_cast<LONGLONG>(value)) : static_cast<unsigned>(value);
}
LONG DrainCount(LONGLONG& total) noexcept {
    constexpr LONG high = (std::numeric_limits<LONG>::max)();
    constexpr LONG low = (std::numeric_limits<LONG>::min)();
    const LONG value = total > high ? high : total < low ? low : static_cast<LONG>(total);
    total -= value;
    return value;
}

Accumulator g_accumulators[kMaxDevices];
std::atomic<unsigned> g_receivingMask{0},g_focusEpoch{0},g_notificationMask{0};
unsigned g_intervalReports=0;ULONGLONG g_rateStart=0;
mif::PhysicalDevices g_devices;
std::uint64_t g_observedStream = 0; // Capture thread only.
std::uint64_t g_focusAdmissionFloor = 0; // Capture-thread epoch of the last focus flush.
HWINEVENTHOOK g_focusHook = nullptr; // Capture thread only.

mif::RawStartup g_startup;
HWND g_window = nullptr;
bool g_inputWasForeground = false;

// Whether the registration in force switches the legacy mouse messages off.
// Windows applies RIDEV_NOLEGACY to every window of the process, not only to
// the game window, so it is in force only while the game window is the
// foreground window. Any other window the process shows, such as the device
// selection dialog the game opens before it creates its Direct3D device or a
// message box, needs the real messages: without them it never receives
// WM_SETCURSOR or a click, and the busy cursor stays on it. The registration
// lock owns changes; capture reads the current policy atomically.
std::atomic<bool> g_legacySuppressed{false};
std::atomic<HWND> g_registrationWindow{nullptr};
SRWLOCK g_registrationLock = SRWLOCK_INIT;
class RegistrationGuard {
public:
    RegistrationGuard() { AcquireSRWLockExclusive(&g_registrationLock); }
    ~RegistrationGuard() { ReleaseSRWLockExclusive(&g_registrationLock); }
};

void EnsureRegistration(HWND window);

void FaultStreamIfCurrent(std::uint64_t stream) {
    RegistrationGuard guard;
    if (MatchesStream(stream)) g_captureFault.store(true, std::memory_order_release);
}

void CloseStreamLocked() {
    const auto stream = g_stream.load(std::memory_order_relaxed);
    if (!LiveStream(stream)) return;
    g_stream.store(stream + 1, std::memory_order_release);
    g_legacySuppressed.store(false, std::memory_order_release);
    for (auto& slot : g_accumulators) {
        SlotLock lock(slot);
        if (slot.active) ClearState(slot);
    }
}

bool OpenStreamLocked() {
    const auto stream = g_stream.load(std::memory_order_relaxed);
    if (g_captureFault.load(std::memory_order_acquire)) return false;
    if (LiveStream(stream)) return true;
    // Leave room to close the last live token without ever wrapping.
    if (stream == kExhaustedEpoch - 1) {
        g_captureFault.store(true, std::memory_order_release);
        return false;
    }
    g_stream.store(stream + 1, std::memory_order_release);
    return true;
}

bool ObserveStream(std::uint64_t stream) {
    if (!MatchesStream(stream)) return false;
    if (stream != g_observedStream) {
        g_devices = mif::PhysicalDevices{};
        g_inputWasForeground = false;
        legacy::ResetInputState();
        g_observedStream = stream;
    }
    return true;
}

// INPUTSINK delivers packets whether or not the game has focus, so the focus
// rule DirectInput applied has to be reapplied here.
bool g_foreground = false;
LONGLONG g_lastForegroundCheckTicks = 0;
// Alt-tab does not need to be noticed faster than this.
constexpr LONGLONG kForegroundCheckIntervalMicros = 32000;

// The legacy messages are switched off only while the window DirectInput was
// given is in the foreground, which is also the only time the messages posted
// from here have a reader. Before the game names its window, nothing is known
// to be the game, and Windows keeps generating them.
bool ShouldSuppressLegacy(HWND foreground) {
    if (!g_receivingMask.load(std::memory_order_acquire)) return false;
    HWND target = legacy::TargetWindow();
    if (!target || !foreground || !IsWindow(target)) {
        return false;
    }
    HWND root = GetAncestor(target, GA_ROOT);
    return foreground == (root ? root : target);
}

bool GameIsForeground() {
    // Never cache away a real focus excursion when the focus fix is enabled.
    if(!mif::ActiveSettings().fixAltTab){
        LONGLONG now=0;const auto elapsed=inputclock::MicrosSince(g_lastForegroundCheckTicks,&now);
        if(elapsed>=0&&g_lastForegroundCheckTicks&&elapsed<kForegroundCheckIntervalMicros)return g_foreground;
        g_lastForegroundCheckTicks=now;
    }
    const HWND foreground=GetForegroundWindow();
    const HWND target=legacy::TargetWindow();
    DWORD processId=0;
    bool targetForeground=false;
    if(target&&IsWindow(target)){
        const HWND root=GetAncestor(target,GA_ROOT);
        targetForeground=foreground==(root?root:target);
        g_foreground=targetForeground;
    }else g_foreground=foreground&&GetWindowThreadProcessId(foreground,&processId)&&processId==GetCurrentProcessId();
    // Reuse this report's window observation, without caching across reports.
    // Match the registration policy even when cursor correction is disabled.
    const bool suppress=targetForeground&&g_receivingMask.load(std::memory_order_acquire)&&
                        mif::ActiveSettings().fixCursorPosition;
    if (g_window && suppress != g_legacySuppressed &&
        LiveStream(g_stream.load(std::memory_order_acquire))) EnsureRegistration(g_window);
    return g_foreground;
}
void NotifyLostFocus(unsigned focusEpoch) {
    if (!mif::ActiveSettings().fixAltTab) return;
    const auto mask = g_receivingMask.load(std::memory_order_acquire) &
                      g_notificationMask.load(std::memory_order_acquire);
    for (int i = 0; i < kMaxDevices; ++i) {
        if (!(mask & (1u << i))) continue;
        auto& slot = g_accumulators[i];
        SlotLock lock(slot);
        if (!slot.active || !slot.receiving || !slot.focusWakeArmed || !slot.notification ||
            slot.acquiredFocusEpoch == focusEpoch) continue;
        // No report is manufactured. Never signal a released/reacquired slot
        // or re-signal one loss for multiple foreground callbacks.
        if (SetEvent(slot.notification)) slot.focusWakeArmed = false;
        else mif::Record(mif::Event::NotificationFailed, GetLastError());
    }
}

void FlushFocusEpoch(bool force=false) {
    const auto stream = g_stream.load(std::memory_order_acquire);
    if (!ObserveStream(stream) || (!g_inputWasForeground && !force)) return;
    const bool clearHeld = mif::ActiveSettings().fixStuckButtons;
    const ULONG held = g_devices.Held();
    for (auto& slot : g_accumulators) {
        SlotLock lock(slot);
        if (!MatchesStream(stream)) return;
        ClearState(slot);
        if (!clearHeld) slot.buttonsDown = held;
    }
    // ClearState advanced the shared admission counter. Discard older copies
    // before they can seed physical held/absolute state for a later report,
    // even when the foreground already returned before buffered decoding.
    g_focusAdmissionFloor = g_consumerEpoch.load(std::memory_order_acquire);
    if (clearHeld) g_devices.ClearInput();
    else g_devices.ResetMotion();
    g_inputWasForeground = false;
    const auto focusEpoch = ++g_focusEpoch;
    // Publish before waking: an event-driven application may read immediately.
    NotifyLostFocus(focusEpoch);
    legacy::ResetInputState();
    mif::Record(mif::Event::FocusTransition,g_focusEpoch.load(std::memory_order_relaxed));
}
void CALLBACK ForegroundEvent(HWINEVENTHOOK hook,DWORD event,HWND window,LONG,LONG,DWORD,DWORD) {
    if (event != EVENT_SYSTEM_FOREGROUND || !hook || hook != g_focusHook ||
        !g_registrationWindow.load(std::memory_order_acquire) ||
        g_captureFault.load(std::memory_order_acquire)) return;
    const HWND target=legacy::TargetWindow();
    const HWND root=target?GetAncestor(target,GA_ROOT):nullptr;
    if(target&&window!=(root?root:target))FlushFocusEpoch(true);
    mif::RefreshCursorClip();
}

bool CloseOwnedHandle(HANDLE& handle) {
    if (handle && !CloseHandle(handle)) {
        mif::Record(mif::Event::CleanupFailed, GetLastError());
        return false;
    }
    handle = nullptr;
    return true;
}
bool CloseNotification(Accumulator& slot) {
    const bool closed = CloseOwnedHandle(slot.notification);
    const bool retiredClosed = CloseOwnedHandle(slot.retiredNotification);
    return closed && retiredClosed; // Keep failed handles owned; don't reuse the slot yet.
}
bool SlotReceiving(const Accumulator& slot) {
    return slot.active && slot.receiving && LiveStream(g_stream.load(std::memory_order_acquire)) &&
           !g_captureFault.load(std::memory_order_acquire);
}
void SignalSlot(Accumulator& slot) {
    if (slot.notificationPending && slot.notification && SlotReceiving(slot)) {
        if (SetEvent(slot.notification)) slot.notificationPending = false;
        else mif::Record(mif::Event::NotificationFailed, GetLastError());
    }
}
void SignalNotification() {
    const unsigned mask=g_receivingMask.load(std::memory_order_acquire)&g_notificationMask.load(std::memory_order_acquire);
    for (int i=0;i<kMaxDevices;++i) {
        if(!(mask&(1u<<i)))continue;
        auto& slot=g_accumulators[i];SlotLock lock(slot);
        SignalSlot(slot); // Close/replace use the same lock; no borrowed handles escape.
    }
}

void AccumulateMouse(const RAWMOUSE& mouse,HANDLE device=nullptr,AdmissionStamp admission=StampAdmission(),
                     bool generatedInBackground=false) {
    if (admission.epoch == kExhaustedEpoch || !ObserveStream(admission.stream)) {
        if (LiveStream(admission.stream)) mif::Record(mif::Event::StreamDiscardedReports);
        return;
    }
    mif::InputTimingScope processing(mif::LatencyMetric::CaptureProcessing);
    const bool foreground = GameIsForeground();
    // Focus reconciliation can change the registration while processing this report.
    if (!MatchesStream(admission.stream)) {
        mif::Record(mif::Event::StreamDiscardedReports);
        return;
    }
    static bool firstReport=true; // Capture-thread-owned.
    if(firstReport){firstReport=false;mif::Record(mif::Event::RawReportFirst);}
    if(!foreground){if(mif::InputStatisticsEnabled())mif::Record(mif::Event::BackgroundReportDiscarded);FlushFocusEpoch();return;}
    // RIM_INPUTSINK describes when Windows generated this packet, not the
    // foreground window at decode time. A queued background click can outlive
    // an Alt+Tab round trip. Keep current focus/registration reconciliation
    // above, but do not erase valid foreground packets from the same batch.
    if (generatedInBackground) {
        // A focus excursion may have gone unobserved. A delayed, real UP
        // may retire a still-held bit from its own device, but must not become
        // a click or affect a newer focus generation. Other mice can still
        // hold that button. Keep latches from previously valid foreground taps.
        const auto released = admission.epoch < g_focusAdmissionFloor ? 0u :
            g_devices.RetireButtonUps(reinterpret_cast<std::uintptr_t>(device), mouse.usButtonFlags);
        if (released) {
            legacy::RetirePhysicalReleases(released);
            for (auto& slot : g_accumulators) {
                SlotLock lock(slot);
                if (!MatchesStream(admission.stream)) break;
                if (!slot.active || !slot.receiving || slot.epoch > admission.epoch ||
                    !(slot.buttonsDown & released)) continue;
                slot.buttonsDown &= ~released;
                slot.notificationPending = true;
            }
        }
        if (mif::InputStatisticsEnabled()) mif::Record(mif::Event::BackgroundReportDiscarded);
        return;
    }
    if (admission.epoch < g_focusAdmissionFloor) return;
    g_inputWasForeground=true;
    const bool absolute=(mouse.usFlags&MOUSE_MOVE_ABSOLUTE)!=0,desktop=(mouse.usFlags&MOUSE_VIRTUAL_DESKTOP)!=0;
    const auto report=g_devices.Update(reinterpret_cast<std::uintptr_t>(device),absolute,desktop,
        mouse.lLastX,mouse.lLastY,mouse.usButtonFlags,static_cast<SHORT>(mouse.usButtonData),
        absolute?GetSystemMetrics(desktop?SM_CXVIRTUALSCREEN:SM_CXSCREEN):0,
        absolute?GetSystemMetrics(desktop?SM_CYVIRTUALSCREEN:SM_CYSCREEN):0);
    if (!report.accepted) {
        mif::Record(mif::Event::InvalidReport);
        FaultStreamIfCurrent(admission.stream);
        return;
    }
    const unsigned mask=g_receivingMask.load(std::memory_order_acquire);
    for(int index=0;index<kMaxDevices;++index){
        if(!(mask&(1u<<index)))continue;
        Accumulator& slot=g_accumulators[index];SlotLock lock(slot);
        if(!slot.active||!slot.receiving)continue;
        if(slot.epoch>admission.epoch)continue;
        if(!MatchesStream(admission.stream)) { mif::Record(mif::Event::StreamDiscardedReports); return; }
        AddCount(slot.x,report.x);AddCount(slot.y,report.y);AddCount(slot.wheel,report.wheel);AddCount(slot.horizontalWheel,report.horizontalWheel);
        slot.buttonsDown=report.held;
        if(report.pressed){slot.deviceLatched[report.device]|=report.pressed;slot.buttonsLatched|=report.pressed;}
        if(report.x||report.y||report.wheel||report.horizontalWheel||mouse.usButtonFlags){
            slot.notificationPending=true;
            if(processing.Started()){if(!slot.oldestCapture)slot.oldestCapture=processing.Started();slot.newestCapture=processing.Started();if(!slot.oldestPublication)slot.oldestPublication=mif::InputTimestamp();}
        }
    }
    if (!MatchesStream(admission.stream)) return;
    if(mif::InputStatisticsEnabled()){mif::RecordAggregate(mif::Event::AccumulatedX,Magnitude(report.x));mif::RecordAggregate(mif::Event::AccumulatedY,Magnitude(report.y));mif::Record(mif::Event::InputReports);if(g_intervalReports<(std::numeric_limits<unsigned>::max)())++g_intervalReports;}
    if(g_legacySuppressed){legacy::TrackCursor();legacy::PostButtons(report.legacyFlags,static_cast<SHORT>(mouse.usButtonData));}
}
void RemovePhysicalDevice(HANDLE device) {
    const auto stream = g_stream.load(std::memory_order_acquire);
    if (!ObserveStream(stream)) return;
    std::size_t physical=0;const ULONG before=g_devices.Held();
    if(!g_devices.Remove(reinterpret_cast<std::uintptr_t>(device),physical))return;
    const ULONG held=g_devices.Held();
    for (auto& slot : g_accumulators) {
        SlotLock lock(slot);
        if (!MatchesStream(stream)) return;
        if (!slot.active || !slot.receiving) continue;
        slot.deviceLatched[physical]=0;slot.buttonsLatched=0;
        for(auto bits:slot.deviceLatched)slot.buttonsLatched|=bits;
        slot.buttonsDown=held;slot.notificationPending=true;
    }
    if(g_legacySuppressed&&GameIsForeground()&&MatchesStream(stream)){
        USHORT flags=0;for(unsigned b=0;b<5;++b)if((before&~held)&(1u<<b))flags|=static_cast<USHORT>(2u<<(2*b));legacy::PostButtons(flags,0);
    }
    mif::Record(mif::Event::DeviceRemoved,static_cast<unsigned>(physical+1));
}

// Reads one WM_INPUT payload.
void ReadRawInput(HRAWINPUT handle, bool backgroundMessage=false) {
    if(mif::InputStatisticsEnabled())mif::Record(mif::Event::IndividualReads);
    alignas(8) BYTE storage[sizeof(RAWINPUT) + 16] = {};
    UINT size = sizeof(storage);
    const auto admission = StampAdmission();
    const UINT copied = GetRawInputData(handle, RID_INPUT, storage, &size,
                                       sizeof(RAWINPUTHEADER));
    if (!MatchesStream(admission.stream)) {
        if (LiveStream(admission.stream) && copied != static_cast<UINT>(-1))
            mif::Record(mif::Event::StreamDiscardedReports);
        return;
    }
    if (copied == static_cast<UINT>(-1)) {
        const auto error = GetLastError();
        FaultStreamIfCurrent(admission.stream);
        mif::Record(mif::Event::RawReadFailed, error);
        return;
    }
    if (copied < sizeof(RAWINPUTHEADER) || copied > sizeof(storage)) {
        FaultStreamIfCurrent(admission.stream);
        mif::Record(mif::Event::RawReadFailed, ERROR_INVALID_DATA);
        return;
    }
    const RAWINPUT* input = reinterpret_cast<const RAWINPUT*>(storage);
    if (input->header.dwSize < sizeof(RAWINPUTHEADER) || input->header.dwSize > copied) {
        FaultStreamIfCurrent(admission.stream);
        mif::Record(mif::Event::RawReadFailed, ERROR_INVALID_DATA);
        return;
    }
    if (input->header.dwType != RIM_TYPEMOUSE) return;
    constexpr UINT mouseBytes = static_cast<UINT>(offsetof(RAWINPUT, data) + sizeof(RAWMOUSE));
    if (copied < mouseBytes || input->header.dwSize < mouseBytes) {
        FaultStreamIfCurrent(admission.stream);
        mif::Record(mif::Event::RawReadFailed, ERROR_INVALID_DATA);
        return;
    }
    AccumulateMouse(input->data.mouse,input->header.hDevice,admission,
                    backgroundMessage || GET_RAWINPUT_CODE_WPARAM(input->header.wParam) == RIM_INPUTSINK);
}

// GetRawInputData must precede default processing of foreground WM_INPUT.
// Use this path in both WndProc and the manually drained thread queue.
void ProcessRawMessage(HWND window, WPARAM wParam, LPARAM lParam) {
    ReadRawInput(reinterpret_cast<HRAWINPUT>(lParam), GET_RAWINPUT_CODE_WPARAM(wParam) == RIM_INPUTSINK);
    if (GET_RAWINPUT_CODE_WPARAM(wParam) == RIM_INPUT)
        DefWindowProcW(window, WM_INPUT, wParam, lParam);
}

alignas(8) BYTE g_batchStorage[mif::kInitialRawBuffer]{};
std::unique_ptr<std::uint64_t[]> g_largeBatch;
std::size_t g_batchCapacity=sizeof(g_batchStorage);
mif::DrainBudget g_drainBudget;
BYTE* BatchStorage(){return g_largeBatch?reinterpret_cast<BYTE*>(g_largeBatch.get()):g_batchStorage;}
bool g_bufferedActive=false,g_wow64=false;
void BufferedPacket(const mif::BufferedMouse& packet,void* context){
    RAWMOUSE mouse{};mouse.usFlags=packet.flags;mouse.usButtonFlags=packet.buttons;
    mouse.usButtonData=static_cast<USHORT>(packet.wheel);mouse.lLastX=packet.x;mouse.lLastY=packet.y;
    AccumulateMouse(mouse,reinterpret_cast<HANDLE>(packet.device),*static_cast<const AdmissionStamp*>(context),
                    packet.inputCode == RIM_INPUTSINK);
}
bool ReadBufferedBatch(){
    const bool statistics=mif::InputStatisticsEnabled();
    LONGLONG started=0;
    if(statistics){inputclock::MicrosSince(0,&started);mif::Record(mif::Event::BufferedReads);}
    UINT bytes=static_cast<UINT>(g_batchCapacity);
    auto admission=StampAdmission();
    UINT count=GetRawInputBuffer(reinterpret_cast<PRAWINPUT>(BatchStorage()),&bytes,sizeof(RAWINPUTHEADER));
    if(count==static_cast<UINT>(-1) && GetLastError()==ERROR_INSUFFICIENT_BUFFER){
        // Only capacity failures can grow storage. An API failure removes no
        // successful batch and must never cause a previously published prefix to replay.
        const auto capacity=mif::NextBufferCapacity(g_batchCapacity,bytes,g_wow64);
        if(capacity){
            std::unique_ptr<std::uint64_t[]> next(new(std::nothrow) std::uint64_t[capacity/8]);
            if(next){
                g_largeBatch=std::move(next);g_batchCapacity=capacity;
                mif::Record(mif::Event::BufferGrown,static_cast<unsigned>(capacity));
                bytes=static_cast<UINT>(capacity);
                if(statistics)mif::Record(mif::Event::BufferedReads);
                admission=StampAdmission();
                count=GetRawInputBuffer(reinterpret_cast<PRAWINPUT>(BatchStorage()),&bytes,sizeof(RAWINPUTHEADER));
            }
        }
    }
    if(count==static_cast<UINT>(-1)){
        mif::Record(mif::Event::RawBufferFailed,GetLastError());g_bufferedActive=false;mif::Record(mif::Event::RawMode,0);return false;
    }
    if(!count)return false;
    mif::BatchResult result;
    { mif::InputTimingScope decode(mif::LatencyMetric::BufferedDecode);
      result=mif::DecodeRawBuffer(BatchStorage(),g_batchCapacity,count,g_wow64,&BufferedPacket,&admission); }
    if(statistics && mif::InputStatisticsEnabled()){
        mif::RecordAggregate(mif::Event::BufferedReports,static_cast<unsigned>(result.processed));
        mif::RecordAggregate(mif::Event::NonMouseReports,static_cast<unsigned>(result.nonMouse));
        mif::Record(mif::Event::BufferedBatches,count);
        LONGLONG now=0;const auto micros=started?inputclock::MicrosSince(started,&now):-1;
        if(micros>=0 && mif::InputStatisticsEnabled()){mif::Record(mif::Event::ProcessingSamples);mif::RecordAggregate(mif::Event::ProcessingMicros,static_cast<unsigned>((std::min)(micros,static_cast<LONGLONG>((std::numeric_limits<unsigned>::max)()))));}
    }
    if(!result.valid){
        // Loss is a fault diagnostic even when performance statistics are off.
        // Only this consumed malformed batch is counted, never earlier batches.
        mif::RecordAggregate(mif::Event::DiscardedReports,count);
        // These records have already left the OS queue. Never replay a prefix
        // or pretend an API fallback can recover an invalid consumed batch.
        mif::Record(mif::Event::RawBufferFailed, ERROR_INVALID_DATA);
        FaultStreamIfCurrent(admission.stream);
        g_bufferedActive = false;
        return false;
    }
    // Only mouse TLC packets have the fixed 40/48-byte wire extent. Do not
    // infer queue fullness from arbitrary HID sizes or pcbSize query semantics.
    const std::size_t packetBytes=g_wow64?48u:40u;
    return !result.nonMouse && count>=g_batchCapacity/packetBytes;
}
void DrainBufferedInput(){
    LONGLONG started=0;inputclock::MicrosSince(0,&started);
    bool full=false;
    for(unsigned batch=0;batch<g_drainBudget.BatchLimit();++batch){
        full=ReadBufferedBatch();
        // Never retain a completed batch to fill the next one.
        SignalNotification();
        if(!full)break;
        // At the hard cap there is no next batch to authorize: skip QPC and
        // its x86 64-bit divisions. Time checks between earlier batches stay.
        LONGLONG now=0;const auto elapsed=started && batch+1<g_drainBudget.BatchLimit()?
            inputclock::MicrosSince(started,&now):-1;
        if(g_drainBudget.ShouldYield(batch+1,elapsed,mif::ActiveSettings().lowLatencyMode)){
            if(mif::InputStatisticsEnabled())mif::Record(mif::Event::BufferBudgetYield);
            break;
        }
    }
    g_drainBudget.Finish(full);
}

// Win32 exposes the tuple, but no owner identity or conditional write. Check
// immediately before changing it, and confirm the result of our own writes.
struct MouseRegistration {
    RAWINPUTDEVICE device{};
    bool present = false;
    bool pageCoversMouse = false;
};
RAWINPUTDEVICE g_ownedRegistration{}; // Complete successful request; registration-lock-owned.
RAWINPUTDEVICE g_observedRegistration{}; // Exact confirmed query, not a normalized request.
bool g_overlayPaused = false; // Registration-lock-owned.

bool SameRegistration(const RAWINPUTDEVICE& a, const RAWINPUTDEVICE& b) {
    return a.usUsagePage == b.usUsagePage && a.usUsage == b.usUsage &&
           a.dwFlags == b.dwFlags && a.hwndTarget == b.hwndTarget;
}
bool MatchesRequestedRegistration(const RAWINPUTDEVICE& observed,const RAWINPUTDEVICE& requested) {
    auto normalized=requested;
    // Tolerate the native omission only when comparing a requested write to
    // its first successful query. Later observations are compared exactly.
    if((requested.dwFlags&RIDEV_DEVNOTIFY)&&!(observed.dwFlags&RIDEV_DEVNOTIFY))
        normalized.dwFlags&=~static_cast<DWORD>(RIDEV_DEVNOTIFY);
    return SameRegistration(observed,normalized);
}
void ClearOwnedRegistration() {
    g_ownedRegistration={};g_observedRegistration={};
}
void ConfirmPendingRegistration(const MouseRegistration& current) {
    // A successful write can precede a transient query failure. Its first
    // successful observation establishes the exact identity for future checks.
    if(g_ownedRegistration.hwndTarget&&!g_observedRegistration.hwndTarget&&
       current.present&&!current.pageCoversMouse&&
       MatchesRequestedRegistration(current.device,g_ownedRegistration))
        g_observedRegistration=current.device;
}

DWORD FindMouseRegistration(MouseRegistration& result) {
    constexpr UINT stackCapacity = 32;
    constexpr auto capacityLimit = (std::numeric_limits<std::ptrdiff_t>::max)() / sizeof(RAWINPUTDEVICE);
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        UINT count = 0;
        if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == static_cast<UINT>(-1))
            return GetLastError();
        if (!count) return ERROR_SUCCESS;
        if (count > capacityLimit) return ERROR_INVALID_DATA;
        RAWINPUTDEVICE stack[stackCapacity]{};
        std::unique_ptr<RAWINPUTDEVICE[]> extra;
        if (count > stackCapacity) {
            extra.reset(new (std::nothrow) RAWINPUTDEVICE[count]);
            if (!extra) return ERROR_NOT_ENOUGH_MEMORY;
        }
        auto* devices = extra ? extra.get() : stack;
        UINT capacity = count;
        const UINT read = GetRegisteredRawInputDevices(devices, &capacity, sizeof(RAWINPUTDEVICE));
        if (read == static_cast<UINT>(-1)) {
            const DWORD error = GetLastError();
            if (error == ERROR_INSUFFICIENT_BUFFER) continue;
            return error;
        }
        if (read > count) return ERROR_INVALID_DATA;
        for (UINT i = 0; i < read; ++i) {
            const auto& item = devices[i];
            if (item.usUsagePage != 1) continue;
            if (item.usUsage == 0 && (item.dwFlags & RIDEV_PAGEONLY)) result.pageCoversMouse = true;
            if (item.usUsage == 2) {
                if (result.present) return ERROR_INVALID_DATA;
                result.device = item;
                result.present = true;
            }
        }
        return ERROR_SUCCESS;
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

bool HeldByDriverOverlay(HWND target) {
    if (!target || !IsWindow(target) || !GetModuleHandleW(L"nvspcap.dll")) {
        return false;
    }
    wchar_t name[64] = {};
    GetClassNameW(target, name, static_cast<int>(sizeof(name) / sizeof(name[0])));
    return lstrcmpW(name, kDriverOverlayClassName) == 0;
}

void SetOverlayPausedLocked(bool paused) {
    if (paused == g_overlayPaused) return;
    g_overlayPaused = paused;
    mif::Record(mif::Event::RegistrationOverlayPause, paused ? 1u : 0u);
}

bool IsOwnedRegistration(const MouseRegistration& current) {
    return g_observedRegistration.hwndTarget && current.present &&
           SameRegistration(current.device, g_observedRegistration);
}

bool RemoveOwnedRegistrationLocked(mif::Event failure) {
    if (!g_ownedRegistration.hwndTarget) return true;
    MouseRegistration current;
    DWORD error = FindMouseRegistration(current);
    if(error==ERROR_SUCCESS)ConfirmPendingRegistration(current);
    if (error == ERROR_SUCCESS && IsOwnedRegistration(current)) {
        const RAWINPUTDEVICE remove{1, 2, RIDEV_REMOVE, nullptr};
        if (RegisterRawInputDevices(&remove, 1, sizeof(remove))) mif::Record(mif::Event::RegistrationYield);
        else error = GetLastError();
    }
    if (error != ERROR_SUCCESS) {
        mif::Record(failure, error);
        return false;
    }
    ClearOwnedRegistration();
    return true;
}

void YieldRegistrationLocked() {
    if (g_receivingMask.load(std::memory_order_relaxed)) return;
    CloseStreamLocked();
    SetOverlayPausedLocked(false);
    // A detached worker removes its lease after closing the cursor session.
    if (g_registrationWindow.load(std::memory_order_acquire))
        RemoveOwnedRegistrationLocked(mif::Event::RegistrationFailed);
}

bool FailRegistrationLocked(bool active, mif::Event event, DWORD error = ERROR_SUCCESS) {
    mif::Record(event, error);
    if (active) {
        g_captureFault.store(true, std::memory_order_release);
        CloseStreamLocked();
    }
    return false;
}

bool EnsureRegistrationLocked(HWND window, bool enabling) {
    if (!window || window != g_registrationWindow.load(std::memory_order_acquire) ||
        g_captureFault.load(std::memory_order_acquire)) return false;
    const bool active = g_receivingMask.load(std::memory_order_relaxed) != 0;
    if (!active && !enabling) {
        YieldRegistrationLocked();
        return false;
    }

    MouseRegistration current;
    const DWORD error = FindMouseRegistration(current);
    if (error != ERROR_SUCCESS) return FailRegistrationLocked(active, mif::Event::RegistrationFailed, error);
    ConfirmPendingRegistration(current);

    const bool owned = IsOwnedRegistration(current);
    if (current.pageCoversMouse || (current.present && !owned)) {
        if (!current.pageCoversMouse && active && mif::ActiveSettings().overlaySupport &&
            HeldByDriverOverlay(current.device.hwndTarget)) {
            CloseStreamLocked();
            SetOverlayPausedLocked(true);
            return false;
        }
        if (!owned) ClearOwnedRegistration();
        return FailRegistrationLocked(active, mif::Event::RegistrationConflict);
    }
    if (!current.present) {
        ClearOwnedRegistration();
        CloseStreamLocked();
    }
    const bool suppress = ShouldSuppressLegacy(GetForegroundWindow()) && mif::ActiveSettings().fixCursorPosition;
    // INPUTSINK delivers to a message-only window without making it foreground.
    const RAWINPUTDEVICE desired{1, 2, RIDEV_INPUTSINK |
        (mif::ActiveSettings().hotPlugSupport ? RIDEV_DEVNOTIFY : 0u) |
        (suppress ? RIDEV_NOLEGACY : 0u), window};

    // A positively identified late ReShade add-on observer gets one resync.
    static HMODULE notifiedObserver = nullptr; // Registration-lock-owned.
    HMODULE observer = nullptr;
    if (owned && SameRegistration(g_ownedRegistration, desired) && mif::ActiveSettings().overlaySupport) {
        observer = GetModuleHandleW(L"d3d9.dll");
        if (!observer) observer = GetModuleHandleW(L"dxgi.dll");
        if (observer == notifiedObserver || !observer ||
            !GetProcAddress(observer, "ReShadeRegisterAddon") ||
            !GetProcAddress(observer, "ReShadeUnregisterAddon")) observer = nullptr;
    }
    if (!owned || !SameRegistration(g_ownedRegistration, desired) || observer) {
        // Foreground/overlay preparation may run arbitrary third-party code.
        // Recheck the exact observed precondition at the write boundary. Win32
        // has no atomic compare-and-register; do not widen that unavoidable gap.
        MouseRegistration beforeWrite;
        const DWORD finalError=FindMouseRegistration(beforeWrite);
        if(finalError!=ERROR_SUCCESS)
            return FailRegistrationLocked(active,mif::Event::RegistrationFailed,finalError);
        if(beforeWrite.present!=current.present || beforeWrite.pageCoversMouse!=current.pageCoversMouse ||
           (current.present&&!SameRegistration(beforeWrite.device,current.device)))
            return FailRegistrationLocked(active,mif::Event::RegistrationConflict);
        if (!RegisterRawInputDevices(&desired, 1, sizeof(desired)))
            return FailRegistrationLocked(active, mif::Event::RegistrationFailed, GetLastError());
        g_ownedRegistration = desired;
        g_observedRegistration={};
        MouseRegistration confirmed;
        const DWORD verifyError = FindMouseRegistration(confirmed);
        if (verifyError != ERROR_SUCCESS)
            return FailRegistrationLocked(active, mif::Event::RegistrationFailed, verifyError);
        ConfirmPendingRegistration(confirmed);
        if (!IsOwnedRegistration(confirmed) || confirmed.pageCoversMouse) {
            ClearOwnedRegistration();
            return FailRegistrationLocked(active, mif::Event::RegistrationConflict);
        }
        if (observer) {
            notifiedObserver = observer;
            mif::Record(mif::Event::OverlayObserverResync);
        } else mif::Record(mif::Event::RegistrationApplied, desired.dwFlags);
    }
    g_legacySuppressed.store(suppress, std::memory_order_release);
    SetOverlayPausedLocked(false);
    return true;
}
void EnsureRegistration(HWND window) {
    RegistrationGuard guard;
    if (EnsureRegistrationLocked(window, false)) OpenStreamLocked();
}

LRESULT CALLBACK RawInputWndProc(HWND window, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    if (window != g_registrationWindow.load(std::memory_order_acquire) ||
        !window || g_captureFault.load(std::memory_order_acquire))
        return DefWindowProcW(window, message, wParam, lParam);
    switch (message) {
        case WM_INPUT:
            ProcessRawMessage(window, wParam, lParam);
            return 0;
        case WM_INPUT_DEVICE_CHANGE:
            if(wParam==GIDC_REMOVAL) RemovePhysicalDevice(reinterpret_cast<HANDLE>(lParam));
            else if(wParam==GIDC_ARRIVAL && ObserveStream(g_stream.load(std::memory_order_acquire))){
                bool duplicate=false;
                if(!g_devices.Arrive(static_cast<std::uintptr_t>(lParam),duplicate)) mif::Record(mif::Event::DeviceCapacity);
                else mif::Record(duplicate?mif::Event::DuplicateArrival:mif::Event::DeviceArrived);
            }
            SignalNotification();return 0;
        case WM_TIMER:
            if(wParam==kFocusTimerId){if(mif::InputStatisticsEnabled())mif::Record(mif::Event::FocusTimerTicks);if(!GameIsForeground())FlushFocusEpoch();mif::RefreshCursorClip();return 0;}
            if (wParam == kMaintenanceTimerId) {
                EnsureRegistration(window);
                if(mif::InputStatisticsEnabled()){unsigned active=0;for(unsigned mask=g_receivingMask.load(std::memory_order_acquire);mask;mask>>=1)active+=mask&1u;mif::Record(mif::Event::ActiveConsumers,active);const auto now=GetTickCount64();const auto elapsed=now-g_rateStart;
                    if(g_rateStart&&elapsed){const auto rate=static_cast<ULONGLONG>(g_intervalReports)*1000/elapsed;mif::Record(mif::Event::InputRate,static_cast<unsigned>((std::min)(rate,static_cast<ULONGLONG>((std::numeric_limits<unsigned>::max)()))));}
                    g_intervalReports=0;g_rateStart=now;
                }
                legacy::RefreshTargetMetrics();mif::RefreshCursorClip();
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

struct RawWindowLease {
    HINSTANCE instance = nullptr;
    bool ownClass = false, timer = false, focusTimer = false, clipSession = false;

    ~RawWindowLease() {
        bool clean = true;
        {
            RegistrationGuard guard;
            g_registrationWindow.store(nullptr, std::memory_order_release);
            CloseStreamLocked();
            g_startup.BeginStop();
        }
        if (clipSession) {
            mif::CloseCaptureClipSession();
            // A Ready generation cannot restart. Retire camera ownership even
            // when no proxy is called again or native fallback is disabled.
            mif::SuspendDynamicSensitivity();
        }
        {
            RegistrationGuard guard;
            clean = RemoveOwnedRegistrationLocked(mif::Event::RegistrationRestoreFailed);
        }
        const auto focusHook = g_focusHook;
        g_focusHook = nullptr;
        if (focusHook && !UnhookWinEvent(focusHook)) { mif::Record(mif::Event::CleanupFailed,GetLastError()); clean = false; }
        if (focusTimer && !KillTimer(g_window,kFocusTimerId)) { mif::Record(mif::Event::CleanupFailed,GetLastError()); clean = false; }
        if (timer && !KillTimer(g_window,kMaintenanceTimerId)) { mif::Record(mif::Event::CleanupFailed,GetLastError()); clean = false; }
        if (g_window && !DestroyWindow(g_window)) { mif::Record(mif::Event::CleanupFailed,GetLastError()); clean = false; }
        g_window = nullptr;
        if (ownClass && !UnregisterClassW(kWindowClassName,instance)) { mif::Record(mif::Event::CleanupFailed,GetLastError()); clean = false; }
        if (!clean) g_startup.BlockRetries(); // Bound resource growth after cleanup failure.
    }
};
DWORD WINAPI RawInputThread(LPVOID) {
    inputclock::Initialize();
    RawWindowLease lease;
    lease.instance = GetModuleHandleW(nullptr);
    if (!lease.instance) return GetLastError();
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &RawInputWndProc;
    windowClass.hInstance = lease.instance;
    windowClass.lpszClassName = kWindowClassName;
    if (RegisterClassExW(&windowClass)) lease.ownClass = true;
    else {
        const DWORD error = GetLastError(); WNDCLASSEXW existing{}; existing.cbSize = sizeof(existing);
        if (error != ERROR_CLASS_ALREADY_EXISTS || !GetClassInfoExW(lease.instance, kWindowClassName, &existing) || existing.lpfnWndProc != &RawInputWndProc || existing.hInstance != lease.instance) {
            mif::Record(mif::Event::WindowClassFailed, error); return error;
        }
    }
    g_window = CreateWindowExW(0, kWindowClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, lease.instance, nullptr);
    if (!g_window) { const DWORD error = GetLastError(); mif::Record(mif::Event::WindowFailed, error); return error; }
    if (!SetTimer(g_window, kMaintenanceTimerId, kMaintenanceTimerInterval, nullptr)) { const DWORD error = GetLastError(); mif::Record(mif::Event::TimerFailed, error); return error; }
    lease.timer = true;
    if(mif::ActiveSettings().fixAltTab||mif::ActiveSettings().fixCursorClip){
        if(!SetTimer(g_window,kFocusTimerId,kFocusTimerInterval,nullptr)){mif::Record(mif::Event::TimerFailed,GetLastError());return GetLastError();}
        lease.focusTimer=true;
    }
    if(mif::ActiveSettings().fixAltTab){
        g_focusHook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,&ForegroundEvent,0,0,WINEVENT_OUTOFCONTEXT);
        if(!g_focusHook){mif::Record(mif::Event::FocusHookFailed,GetLastError());return GetLastError();}
    }
    g_bufferedActive=mif::ActiveSettings().bufferedInput;
    BOOL wow=FALSE;
    if(!IsWow64Process(GetCurrentProcess(),&wow)){g_bufferedActive=false;mif::Record(mif::Event::RawBufferFailed,GetLastError());}
    g_wow64=wow!=FALSE;
    mif::Record(mif::Event::RawMode,g_bufferedActive?(g_wow64?2u:1u):0u);
    g_rateStart=GetTickCount64();g_intervalReports=0;g_drainBudget=mif::DrainBudget{};
    mif::OpenCaptureClipSession();
    lease.clipSession = true;
    g_registrationWindow.store(g_window, std::memory_order_release);
    g_startup.PublishReady();

    // The thread runs at normal priority on purpose. It wakes once per packet,
    // and above normal would make it preempt the game thread thousands of
    // times a second for a latency gain the game cannot observe, because it
    // reads the accumulator once per frame.
    MSG message;
    BOOL messageResult = 0;
    while (!g_captureFault.load(std::memory_order_acquire) &&
           (messageResult = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (g_captureFault.load(std::memory_order_acquire)) break;
        if(mif::InputStatisticsEnabled())mif::Record(mif::Event::RawWakeups);
        if (message.message == WM_INPUT) {
            mif::InputTimingScope burst(mif::LatencyMetric::RawBurst);
            ProcessRawMessage(message.hwnd, message.wParam, message.lParam);
            if (g_captureFault.load(std::memory_order_acquire)) break;
            // The current message has already been removed by GetMessage and
            // is always read individually. Buffered API owns only queued records.
            if(g_bufferedActive)DrainBufferedInput();
            else {
                MSG queued;
                constexpr unsigned kMaxMessagesPerBurst=256;
                for(unsigned count=1;count<kMaxMessagesPerBurst&&PeekMessageW(&queued,nullptr,WM_INPUT,WM_INPUT,PM_REMOVE);++count) {
                    // PeekMessage returns WM_QUIT regardless of its min/max filters.
                    if (queued.message == WM_QUIT) return 0;
                    ProcessRawMessage(queued.hwnd,queued.wParam,queued.lParam);
                }
            }
            SignalNotification();
            // Timer messages are low priority in GetMessage. Explicitly give
            // one pending control tick progress even during continuous input.
            MSG control{};
            for (const UINT filter : {static_cast<UINT>(WM_INPUT_DEVICE_CHANGE), static_cast<UINT>(WM_TIMER)}) {
                if (PeekMessageW(&control, nullptr, filter, filter, PM_REMOVE)) {
                    if (control.message == WM_QUIT) return 0;
                    TranslateMessage(&control);
                    DispatchMessageW(&control);
                }
            }
            continue;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return messageResult < 0 ? GetLastError() : 0;
}


} // namespace

bool Start() {
    return g_startup.Start(&RawInputThread) &&
           g_registrationWindow.load(std::memory_order_acquire) &&
           !g_captureFault.load(std::memory_order_acquire);
}

int AcquireSlot() {
    for (int index = 0; index < kMaxDevices; ++index) {
        Accumulator& slot = g_accumulators[index];
        SlotLock lock(slot);
        if (!slot.active) {
            if (!CloseNotification(slot)) continue;
            ClearState(slot);slot.receiving=false;
            slot.active = true; // Publish only after initialization, under producer's lock.
            return index;
        }
    }
    return kInvalidSlot;
}

void ReleaseSlot(int index) {
    if (index < 0 || index >= kMaxDevices) return;
    RegistrationGuard guard;
    {
        Accumulator& slot = g_accumulators[index];
        SlotLock lock(slot);
        if (!slot.active) {
            CloseNotification(slot);
            return;
        }
        slot.active = false;
        slot.receiving = false;
        g_receivingMask.fetch_and(~(1u<<index),std::memory_order_release);
        g_notificationMask.fetch_and(~(1u<<index),std::memory_order_release);
        ClearState(slot);
        CloseNotification(slot);
    }
    YieldRegistrationLocked();
}

void Reset(int index) {
    if (index < 0 || index >= kMaxDevices) return;
    Accumulator& slot = g_accumulators[index];
    SlotLock lock(slot);
    ClearState(slot);
}

bool Take(int index, MouseSample* sample) {
    if (!sample) return false;
    *sample = MouseSample{};
    if (index < 0 || index >= kMaxDevices) return false;
    Accumulator& slot = g_accumulators[index];
    LONGLONG oldest=0,newest=0,publication=0,end=0;
    {
        SlotLock lock(slot);
        if (!SlotReceiving(slot)) return false;
        oldest=slot.oldestCapture;newest=slot.newestCapture;publication=slot.oldestPublication;
        if(oldest||newest||publication)end=mif::InputTimestamp();
        sample->x = DrainCount(slot.x);
        sample->y = DrainCount(slot.y);
        sample->wheel = DrainCount(slot.wheel);sample->horizontalWheel=DrainCount(slot.horizontalWheel);
        sample->buttons = slot.buttonsDown | (mif::ActiveSettings().buttonLatch?slot.buttonsLatched:0u);
        if(slot.buttonsLatched){slot.buttonsLatched = 0;for(auto& bits:slot.deviceLatched)bits=0;}
        slot.notificationPending = slot.x != 0 || slot.y != 0 || slot.wheel != 0 || slot.horizontalWheel!=0;
        if(!slot.notificationPending)slot.oldestCapture=slot.newestCapture=slot.oldestPublication=0;
        SignalSlot(slot); // Event lifetime and retained remainder remain protected.
    }
    // One coherent consumption endpoint; conversions and histogram atomics
    // never lengthen the protected input transaction.
    mif::RecordInputDuration(mif::LatencyMetric::OldestInputAge,oldest,end);
    mif::RecordInputDuration(mif::LatencyMetric::NewestInputAge,newest,end);
    mif::RecordInputDuration(mif::LatencyMetric::OldestPublicationAge,publication,end);
    if(mif::InputStatisticsEnabled()){mif::RecordAggregate(mif::Event::ConsumedX,Magnitude(sample->x));mif::RecordAggregate(mif::Event::ConsumedY,Magnitude(sample->y));}
    return true;
}

bool SetConsumerEnabled(int index, bool enabled, unsigned* acquiredFocusEpoch) {
    if (index < 0 || index >= kMaxDevices) return false;
    RegistrationGuard guard;
    auto& slot = g_accumulators[index];
    {
        SlotLock lock(slot);
        if (!slot.active) return false;
    }
    const HWND window = g_registrationWindow.load(std::memory_order_acquire);
    const bool verified = enabled && window && g_startup.State() == mif::InitState::Ready &&
                          EnsureRegistrationLocked(window, true);
    unsigned focusEpoch = 0;
    {
        SlotLock lock(slot);
        ClearState(slot);
        slot.receiving = verified && !g_captureFault.load(std::memory_order_acquire);
        slot.focusWakeArmed = slot.receiving;
        if (slot.receiving) {
            focusEpoch = g_focusEpoch.load(std::memory_order_acquire);
            slot.acquiredFocusEpoch = focusEpoch;
            g_receivingMask.fetch_or(1u<<index,std::memory_order_release);
        }
        else g_receivingMask.fetch_and(~(1u<<index),std::memory_order_release);
    }
    if (verified && OpenStreamLocked()) {
        if (acquiredFocusEpoch) *acquiredFocusEpoch = focusEpoch;
        return true;
    }
    if (verified) {
        SlotLock lock(slot);
        slot.receiving = false;
        g_receivingMask.fetch_and(~(1u<<index),std::memory_order_release);
    }
    YieldRegistrationLocked();
    return !enabled;
}
void YieldRegistrationIfIdle() {
    RegistrationGuard guard;
    YieldRegistrationLocked();
}
bool CaptureStopped() {
    if (g_captureFault.load(std::memory_order_acquire)) return true;
    const auto state = g_startup.State();
    return state == mif::InitState::Stopping || state == mif::InitState::Failed || state == mif::InitState::Fallback;
}
bool ConsumerActive(int index) {
    if (index < 0 || index >= kMaxDevices) return false;
    auto& slot = g_accumulators[index];
    SlotLock lock(slot);
    return SlotReceiving(slot);
}
unsigned FocusEpoch(){return g_focusEpoch.load(std::memory_order_acquire);}

bool SetNotificationEvent(int index, HANDLE event) {
    if (index < 0 || index >= kMaxDevices) { SetLastError(ERROR_INVALID_PARAMETER); return false; }
    Accumulator& slot = g_accumulators[index];
    SlotLock lock(slot);
    if (!slot.active) { SetLastError(ERROR_INVALID_PARAMETER); return false; }
    // Refuse further allocation until failed cleanup has succeeded. This also
    // bounds ownership during injected/multiple CloseHandle failures.
    if (!CloseOwnedHandle(slot.retiredNotification)) return false;
    HANDLE duplicate = nullptr;
    if (event && !DuplicateHandle(GetCurrentProcess(), event, GetCurrentProcess(),
                                  &duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        mif::Record(mif::Event::NotificationFailed, GetLastError());
        return false;
    }
    if (!CloseOwnedHandle(slot.notification)) {
        const DWORD error = GetLastError();
        if (!CloseOwnedHandle(duplicate)) slot.retiredNotification = duplicate;
        SetLastError(error);
        return false;
    }
    slot.notification = duplicate;
    if(duplicate)g_notificationMask.fetch_or(1u<<index,std::memory_order_release);
    else g_notificationMask.fetch_and(~(1u<<index),std::memory_order_release);
    SignalSlot(slot);
    return true;
}

} // namespace rawmouse
