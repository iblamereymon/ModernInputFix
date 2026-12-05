#include "logger_runtime.h"
#include <climits>
namespace mif {
namespace {
DiagnosticCounters counters;
constexpr unsigned kPhaseShift=8;
constexpr unsigned kCategoryMask=(1u<<kPhaseShift)-1;
std::atomic<unsigned> runtimeDiagnostics{0};
static_assert(std::atomic<unsigned>::is_always_lock_free);
static_assert(static_cast<unsigned>(DiagnosticPhase::NotStarted)==0);
}
RuntimeDiagnostics EffectiveRuntimeDiagnostics() noexcept {
    const unsigned state=runtimeDiagnostics.load(std::memory_order_acquire);
    return {static_cast<DiagnosticPhase>(state>>kPhaseShift),state&kCategoryMask};
}
bool InputStatisticsEnabled() noexcept {
    return EffectiveRuntimeDiagnostics().Has(DiagnosticCategory::InputStatistics);
}
bool LatencyStatisticsEnabled() noexcept {
    return EffectiveRuntimeDiagnostics().Has(DiagnosticCategory::LatencyStatistics);
}
bool CameraSamplesEnabled() noexcept {
    return EffectiveRuntimeDiagnostics().Has(DiagnosticCategory::CameraSamples);
}
namespace detail {
bool BeginDiagnostics() noexcept {
    unsigned expected=0;
    return runtimeDiagnostics.compare_exchange_strong(expected,
        static_cast<unsigned>(DiagnosticPhase::Starting)<<kPhaseShift, std::memory_order_acq_rel);
}
void PublishDiagnostics(DiagnosticPhase phase,unsigned categories) noexcept {
    runtimeDiagnostics.store((static_cast<unsigned>(phase)<<kPhaseShift)|categories,std::memory_order_release);
}
void DrainDiagnosticsWhile(DiagnosticOutput sink,void* context) noexcept {
    counters.DrainWhile(sink,context);
}
}
const char* EventName(Event event) noexcept {
    switch(event) {
        case Event::Startup:return "startup";
        case Event::ConfigIssues:return "config.issues";
        case Event::Disabled:return "disabled";
        case Event::MissingExport:return "dinput.export_missing";
        case Event::DinputLoadFailed:return "dinput.load_failed";
        case Event::PinFailed:return "module.pin_failed";
        case Event::BootstrapThreadFailed:return "bootstrap.thread_failed";
        case Event::FreezeUnavailable:return "hooks.freeze_unavailable";
        case Event::HookCreateFailed:return "hooks.create_failed";
        case Event::HookEnableFailed:return "hooks.enable_failed";
        case Event::HookRemoveFailed:return "hooks.remove_failed";
        case Event::HookEnabled:return "hooks.enabled";
        case Event::RawStartFailed:return "raw.thread_failed";
        case Event::RawWaitFailed:return "raw.wait_failed";
        case Event::RawReady:return "raw.ready";
        case Event::RawStopped:return "raw.stopped";
        case Event::WindowClassFailed:return "raw.class_failed";
        case Event::WindowFailed:return "raw.window_failed";
        case Event::RegistrationFailed:return "raw.registration_failed";
        case Event::TimerFailed:return "raw.timer_failed";
        case Event::RegistrationRestoreFailed:return "raw.restore_failed";
        case Event::CleanupFailed:return "resources.cleanup_failed";
        case Event::RawReadFailed:return "raw.read_failed";
        case Event::HookTargetChanged:return "hooks.target_changed";
        case Event::AccumulatorOverflow:return "raw.accumulator_overflow";
        case Event::NotificationFailed:return "raw.notification_failed";
        case Event::NativeFallback:return "input.native_fallback";
        case Event::DpiState:return "dpi.actual_state";
        case Event::DpiFailure:return "dpi.operation_failed";
        case Event::CursorFailure:return "cursor.operation_failed";
        case Event::DeviceCapacity:return "raw.device_capacity_exhausted";
        case Event::DeviceRemoved:return "raw.device_removed";
        case Event::DeviceArrived:return "raw.device_arrived";
        case Event::InputReports:return "raw.reports";
        case Event::InputRate:return "raw.estimated_reports_per_second";
        case Event::IndividualReads:return "raw.individual_api_calls";
        case Event::BufferedReads:return "raw.buffered_api_calls";
        case Event::InvalidReport:return "raw.invalid_report_or_capacity";
        case Event::FocusHookFailed:return "focus.hook_failed";
        case Event::RawMode:return "raw.mode";
        case Event::RawBufferFailed:return "raw.buffer_failed";
        case Event::SensitivityState:return "sensitivity.state";
        case Event::SensitivityFailure:return "sensitivity.local_validation_failed";
        case Event::LegacyPostFailed:return "legacy.post_failed";
        case Event::DuplicateArrival:return "raw.duplicate_arrival_ignored";
        case Event::RegistrationConflict:return "raw.registration_conflict_native_handover";
        case Event::RegistrationYield:return "raw.registration_yielded";
        case Event::RegistrationApplied:return "raw.registration_applied";
        case Event::HookExportReady:return "pipeline.export_hook_installed";
        case Event::HookCreateAReady:return "pipeline.create_a_hook_installed";
        case Event::HookCreateWReady:return "pipeline.create_w_hook_installed";
        case Event::DirectInputIntercepted:return "pipeline.directinput8create_intercepted";
        case Event::ProxyCreated:return "consumer.created";
        case Event::ProxyDestroyed:return "consumer.destroyed";
        case Event::ProxyAcquired:return "consumer.acquired";
        case Event::ProxyUnacquired:return "consumer.unacquired";
        case Event::ProxyAcquireFailed:return "consumer.acquire_failed";
        case Event::ProxyReadFirst:return "consumer.first_raw_read";
        case Event::ProxyMovementFirst:return "consumer.first_movement_returned";
        case Event::ProxyReads:return "consumer.raw_reads";
        case Event::ProxyButtons:return "consumer.button_transition";
        case Event::FallbackReason:return "consumer.native_handover_reason";
        case Event::NativeReadFailed:return "consumer.native_read_failed";
        case Event::RawReportFirst:return "raw.first_report_received";
        case Event::ActiveConsumers:return "consumer.active_count";
        case Event::FocusTransition:return "focus.input_epoch_reset";
        case Event::OverlayObserverResync:return "raw.overlay_observer_resync";
        case Event::BackgroundReportDiscarded:return "raw.background_reports_discarded";
        case Event::BufferedReports:return "raw.buffered_reports";
        case Event::BufferedBatches:return "raw.buffered_batches";
        case Event::NonMouseReports:return "raw.non_mouse_reports";
        case Event::DiscardedReports:return "raw.discarded_buffered_records";
        case Event::ProcessingMicros:return "raw.batch_processing_microseconds";
        case Event::ProcessingSamples:return "raw.batch_timing_samples";
        case Event::AccumulatedX:return "raw.absolute_x_counts";
        case Event::AccumulatedY:return "raw.absolute_y_counts";
        case Event::ConsumedX:return "consumer.absolute_x_counts";
        case Event::ConsumedY:return "consumer.absolute_y_counts";
        case Event::RawWakeups:return "raw.message_wakeups";
        case Event::FocusTimerTicks:return "raw.focus_timer_ticks";
        case Event::CameraProbeFailed:return "camera.probe_failed";
        case Event::CameraTraceDropped:return "camera.trace_dropped";
        case Event::CameraPathActive:return "camera.site_active_index16_path";
        case Event::CameraPathRejected:return "camera.site_rejected";
        case Event::BufferGrown:return "raw.buffer_capacity_bytes";
        case Event::BufferBudgetYield:return "raw.drain_budget_yield";
        case Event::ProxyFormat:return "consumer.format";
        case Event::ProxyCaps:return "consumer.caps";
        case Event::ProxyCapsFailed:return "consumer.caps_failed";
        case Event::RegistrationOverlayPause:return "raw.overlay_registration_pause";
        case Event::StreamDiscardedReports:return "raw.discarded_stale_stream_reports";
        case Event::Count:break;
    }
    return "unknown";
}
void DiagnosticCounters::Record(Event event,unsigned code) noexcept {
    Add(event,1,code);
}
void DiagnosticCounters::Add(Event event,unsigned amount,unsigned code) noexcept {
    if(!amount) return;
    const auto index=static_cast<unsigned>(event);
    if(index>=static_cast<unsigned>(Event::Count)) return;
    auto& c=counters_[index];c.lastCode.store(code,std::memory_order_relaxed);
    unsigned n=c.count.load(std::memory_order_relaxed);
    while(n!=UINT_MAX) {
        const unsigned next=amount>UINT_MAX-n?UINT_MAX:n+amount;
        if(c.count.compare_exchange_weak(n,next,std::memory_order_relaxed)) break;
    }
}
void DiagnosticCounters::Drain(DiagnosticSink sink,void* context) noexcept {
    if(!sink) return;
    struct Context { DiagnosticSink sink; void* user; } state{sink,context};
    DrainWhile([](Event event,unsigned count,unsigned code,void* data) noexcept {
        const auto& destination=*static_cast<Context*>(data);
        destination.sink(event,count,code,destination.user);
        return true;
    },&state);
}
void DiagnosticCounters::DrainWhile(DiagnosticOutput sink,void* context) noexcept {
    if(!sink)return;
    for(unsigned i=0;i<static_cast<unsigned>(Event::Count);++i) {
        auto& c=counters_[i];const unsigned n=c.count.exchange(0,std::memory_order_relaxed);
        if(n&&!sink(static_cast<Event>(i),n,c.lastCode.load(std::memory_order_relaxed),context))return;
    }
}
void Record(Event e,unsigned code) noexcept { counters.Record(e,code); }
void RecordAggregate(Event e,unsigned amount,unsigned code) noexcept { counters.Add(e,amount,code); }
void DrainDiagnostics(DiagnosticSink sink,void* context) noexcept { counters.Drain(sink,context); }
}
