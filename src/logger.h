#pragma once
#include <atomic>
namespace mif {
struct Settings;

enum class DiagnosticCategory : unsigned {
    Verbose=1u, Errors=2u, InputStatistics=4u, LatencyStatistics=8u, CameraSamples=16u
};
enum class DiagnosticPhase : unsigned {
    NotStarted, Starting, Disabled, Running, OpenFailed, HeaderFailed,
    ThreadFailed, WriteFailed, ShortWrite, CapacityReached
};
struct RuntimeDiagnostics {
    DiagnosticPhase phase;
    unsigned categories;
    bool Has(DiagnosticCategory category) const noexcept {
        return (categories & static_cast<unsigned>(category)) != 0;
    }
};
RuntimeDiagnostics EffectiveRuntimeDiagnostics() noexcept;
bool InputStatisticsEnabled() noexcept;
bool LatencyStatisticsEnabled() noexcept;
bool CameraSamplesEnabled() noexcept;

enum class Event : unsigned {
    Startup, ConfigIssues, Disabled, MissingExport, DinputLoadFailed, PinFailed,
    BootstrapThreadFailed, FreezeUnavailable, HookCreateFailed, HookEnableFailed,
    HookRemoveFailed, HookEnabled, RawStartFailed, RawWaitFailed, RawReady,
    RawStopped, WindowClassFailed, WindowFailed, RegistrationFailed, TimerFailed,
    RegistrationRestoreFailed, CleanupFailed, RawReadFailed, HookTargetChanged, AccumulatorOverflow, NotificationFailed, NativeFallback, DpiState, DpiFailure, CursorFailure, DeviceCapacity, DeviceRemoved, DeviceArrived, InputReports, InputRate, IndividualReads, BufferedReads, InvalidReport, FocusHookFailed, RawMode, RawBufferFailed, SensitivityState, SensitivityFailure, LegacyPostFailed, DuplicateArrival, RegistrationConflict, RegistrationYield, RegistrationApplied, HookExportReady, HookCreateAReady, HookCreateWReady, DirectInputIntercepted, ProxyCreated, ProxyDestroyed, ProxyAcquired, ProxyUnacquired, ProxyAcquireFailed, ProxyReadFirst, ProxyMovementFirst, ProxyReads, ProxyButtons, FallbackReason, NativeReadFailed, RawReportFirst, ActiveConsumers, FocusTransition, OverlayObserverResync, BackgroundReportDiscarded, BufferedReports, BufferedBatches, NonMouseReports, DiscardedReports, ProcessingMicros, ProcessingSamples, AccumulatedX, AccumulatedY, ConsumedX, ConsumedY, RawWakeups, FocusTimerTicks, CameraProbeFailed, CameraTraceDropped, CameraPathActive, CameraPathRejected, BufferGrown, BufferBudgetYield,
    ProxyFormat, ProxyCaps, ProxyCapsFailed, RegistrationOverlayPause, StreamDiscardedReports, Count
};
const char* EventName(Event event) noexcept;
using DiagnosticSink=void(*)(Event,unsigned,unsigned,void*) noexcept;
using DiagnosticOutput=bool(*)(Event,unsigned,unsigned,void*) noexcept;
class DiagnosticCounters {
public:
    void Record(Event event,unsigned code=0) noexcept;
    void Add(Event event,unsigned amount,unsigned code=0) noexcept;
    void Drain(DiagnosticSink sink,void* context) noexcept;
    void DrainWhile(DiagnosticOutput sink,void* context) noexcept;
private:
    struct Counter { std::atomic<unsigned> count{0},lastCode{0}; };
    Counter counters_[static_cast<unsigned>(Event::Count)];
};
// Atomics only; callers never perform disk I/O.
void Record(Event event,unsigned code=0) noexcept;
void RecordAggregate(Event event,unsigned amount,unsigned code=0) noexcept;
void DrainDiagnostics(DiagnosticSink sink,void* context) noexcept;
// Bootstrap-only; optional separate writer owns all output.
bool StartDiagnostics(const wchar_t* path,const Settings& settings) noexcept;
bool StartDiagnostics(const wchar_t* path,bool verbose,bool errors) noexcept;
}
