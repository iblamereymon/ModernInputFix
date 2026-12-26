#include "logger_runtime.h"
#include "version.h"
#include "config.h"
#include "camera_probe.h"
#include "sensitivity_fix.h"
#include <windows.h>
#ifdef MIF_HOST_TESTING
#include <thread_crt_stub.h>
#else
#include <process.h>
#endif
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <memory>
#include <new>

namespace mif {
namespace detail {
int FormatLatencyRow(char* line,std::size_t capacity,std::uint64_t uptimeMs,LatencyMetric metric,
                     const LatencySnapshot& s,LatencyOutputState& previous) noexcept {
    if(!s.count||(s.count==previous.count&&s.sumUs==previous.sumUs&&s.maximumUs==previous.maximumUs&&
                  s.sumSaturated==previous.sumSaturated&&s.binsSaturated==previous.binsSaturated&&
                  s.maxLowerBound==previous.maxLowerBound))return 0;
    previous={s.count,s.sumUs,s.maximumUs,s.sumSaturated,s.binsSaturated,s.maxLowerBound};
    const double mean=s.MeanAvailable()?static_cast<double>(s.sumUs)/static_cast<double>(s.count):-1.0;
    return std::snprintf(line,capacity,
        "uptime_ms=%llu metric=%s cumulative_count=%llu count_lower_bound=%u mean_us=%.3f mean_available=%u "
        "median_upper_us=%u p95_upper_us=%u p99_upper_us=%u percentiles_available=%u p999_upper_us=%u "
        "p999_available=%u max_us=%u max_lower_bound=%u sum_saturated=%u bins_saturated=%u live_snapshot=1\r\n",
        static_cast<unsigned long long>(uptimeMs),LatencyName(metric),static_cast<unsigned long long>(s.count),
        static_cast<unsigned>(s.binsSaturated),mean,static_cast<unsigned>(s.MeanAvailable()),
        s.PercentileUpper(50),s.PercentileUpper(95),s.PercentileUpper(99),static_cast<unsigned>(s.PercentilesAvailable()),
        s.Percentile999Available()?s.PercentileUpperPermille(999):0u,static_cast<unsigned>(s.Percentile999Available()),
        s.maximumUs,static_cast<unsigned>(s.maxLowerBound),static_cast<unsigned>(s.sumSaturated),static_cast<unsigned>(s.binsSaturated));
}
} // namespace detail

namespace {
constexpr DWORD kMaxLogBytes=1024*1024,kPathCapacity=32768;
constexpr unsigned Bit(DiagnosticCategory category,bool requested) noexcept {
    return requested?static_cast<unsigned>(category):0u;
}
unsigned RequestedCategories(const Settings& s) noexcept {
    return Bit(DiagnosticCategory::Verbose,s.debug||s.logInputStatistics)|
           Bit(DiagnosticCategory::Errors,s.logErrors)|
           Bit(DiagnosticCategory::InputStatistics,s.logInputStatistics)|
           Bit(DiagnosticCategory::LatencyStatistics,s.logInputStatistics||s.logLatencyStatistics)|
           Bit(DiagnosticCategory::CameraSamples,s.debug&&s.logCameraSamples);
}

// Bootstrap owns the file through the header and initial drain. After thread
// creation succeeds, only the writer callback accesses this context.
struct WriterOutput {
    HANDLE file=INVALID_HANDLE_VALUE;
    DWORD bytes=0;
    RuntimeDiagnostics policy{};

    bool Stop(DiagnosticPhase reason,const char* message) noexcept {
        detail::PublishDiagnostics(reason);
        OutputDebugStringA(message);
        return false;
    }
    void Close() noexcept {
        if(!CloseHandle(file))OutputDebugStringA("ModernInputFix: log close failed\n");
        file=INVALID_HANDLE_VALUE;
    }
    bool Write(const char* text,DWORD size,bool header=false) noexcept {
        if(size>kMaxLogBytes-bytes)
            return Stop(DiagnosticPhase::CapacityReached,"ModernInputFix: log capacity reached\n");
        DWORD written=0;
        if(!WriteFile(file,text,size,&written,nullptr))
            return Stop(header?DiagnosticPhase::HeaderFailed:DiagnosticPhase::WriteFailed,"ModernInputFix: log write failed\n");
        if(written!=size)
            return Stop(header?DiagnosticPhase::HeaderFailed:DiagnosticPhase::ShortWrite,"ModernInputFix: log short write\n");
        bytes+=written;
        if(bytes==kMaxLogBytes)
            return Stop(DiagnosticPhase::CapacityReached,"ModernInputFix: log capacity reached\n");
        return true;
    }
    template<std::size_t N>
    bool WriteLine(const char (&line)[N],int length) noexcept {
        return length<=0||static_cast<std::size_t>(length)>=N||Write(line,static_cast<DWORD>(length));
    }
};
WriterOutput output;

bool Essential(Event e) noexcept {
    switch(e){
    case Event::HookExportReady:case Event::HookCreateAReady:case Event::HookCreateWReady:
    case Event::DirectInputIntercepted:case Event::ProxyCreated:case Event::ProxyReadFirst:
    case Event::ProxyMovementFirst:case Event::RawReportFirst:case Event::HookEnabled:
    case Event::RawReady:case Event::Disabled:case Event::DpiState:case Event::RawMode:
    case Event::SensitivityState:case Event::ProxyFormat:case Event::ProxyCaps:
    case Event::RegistrationOverlayPause:return true;
    default:return false;
    }
}
bool InputStatistic(Event e) noexcept {
    switch(e){
    case Event::ProxyReads:case Event::ProxyButtons:case Event::ActiveConsumers:
    case Event::BackgroundReportDiscarded:case Event::BufferedReports:case Event::BufferedBatches:
    case Event::NonMouseReports:case Event::ProcessingMicros:case Event::ProcessingSamples:
    case Event::AccumulatedX:case Event::AccumulatedY:case Event::ConsumedX:case Event::ConsumedY:
    case Event::RawWakeups:case Event::FocusTimerTicks:case Event::BufferBudgetYield:
    case Event::InputReports:case Event::InputRate:case Event::IndividualReads:case Event::BufferedReads:return true;
    default:return false;
    }
}
bool EventEnabled(const RuntimeDiagnostics& policy,Event event,unsigned code) noexcept {
    if(Essential(event))return true;
    if(InputStatistic(event))return policy.Has(DiagnosticCategory::InputStatistics);
    switch(event){
    case Event::RawStopped:
        return policy.Has(code?DiagnosticCategory::Errors:DiagnosticCategory::Verbose);
    case Event::Startup:case Event::DeviceArrived:case Event::DeviceRemoved:
    case Event::OverlayObserverResync:case Event::DuplicateArrival:case Event::RegistrationYield:
    case Event::RegistrationApplied:case Event::ProxyDestroyed:case Event::ProxyAcquired:
    case Event::ProxyUnacquired:case Event::FocusTransition:case Event::BufferGrown:
    case Event::CameraPathActive:
        return policy.Has(DiagnosticCategory::Verbose);
    default:return policy.Has(DiagnosticCategory::Errors);
    }
}
bool Sink(Event event,unsigned count,unsigned code,void* context) noexcept {
    auto& out=*static_cast<WriterOutput*>(context);
    if(!EventEnabled(out.policy,event,code))return true;
    char line[192]{};
    const int n=std::snprintf(line,sizeof(line),"uptime_ms=%llu event=%s count=%u last_code=%u\r\n",
        static_cast<unsigned long long>(GetTickCount64()),EventName(event),count,code);
    return out.WriteLine(line,n);
}
bool WriteLatency(WriterOutput& out) noexcept {
    if(!out.policy.Has(DiagnosticCategory::LatencyStatistics))return true;
    static std::array<detail::LatencyOutputState,static_cast<unsigned>(LatencyMetric::Count)> previous{};
    for(unsigned i=0;i<previous.size();++i){
        const auto metric=static_cast<LatencyMetric>(i);
        char line[512]{};
        const int n=detail::FormatLatencyRow(line,sizeof(line),GetTickCount64(),metric,
            InputLatency(metric).Snapshot(),previous[i]);
        if(!out.WriteLine(line,n))return false;
    }
    return true;
}
bool WriteCameraTraces(WriterOutput& out) noexcept {
    if(!out.policy.Has(DiagnosticCategory::CameraSamples))return true;
    static bool frequencyObserved=false;
    if(!frequencyObserved){
        LARGE_INTEGER frequency{};
        if(QueryPerformanceFrequency(&frequency)&&frequency.QuadPart>0){
            frequencyObserved=true;
            char line[128]{};
            const int n=std::snprintf(line,sizeof(line),"camera_trace qpc_frequency_hz=%lld\r\n",
                static_cast<long long>(frequency.QuadPart));
            if(!out.WriteLine(line,n))return false;
        }
    }
    std::array<CameraTrace,1024> traces;
    const auto count=DrainCameraTraces(traces.data(),traces.size());
    for(std::size_t i=0;i<count;++i){
        const auto& t=traces[i];
        char line[384]{};
        const int n=std::snprintf(line,sizeof(line),
            "camera_sample qpc=%lld consumer=%u dx=%ld dy=%ld cam=%u mode=%u yaw_rad=%.7f pitch_rad=%.7f "
            "fov_deg=%.5f aspect=%.6f timestep=%.6f seq=%llu phase=directinput_delivery\r\n",
            static_cast<long long>(t.qpc),t.consumer,static_cast<long>(t.x),static_cast<long>(t.y),t.camera.index,t.camera.mode,
            static_cast<double>(t.camera.yaw),static_cast<double>(t.camera.pitch),static_cast<double>(t.camera.fov),
            static_cast<double>(t.camera.aspect),static_cast<double>(t.camera.timeStep),static_cast<unsigned long long>(t.sequence));
        if(!out.WriteLine(line,n))return false;
    }
    return true;
}
bool WriteCameraCoverage(WriterOutput& out) noexcept {
    if(!out.policy.Has(DiagnosticCategory::Verbose))return true;
    static std::array<unsigned,5> previous{};
    for(unsigned i=0;i<previous.size();++i){
        const auto flags=CurrentCameraCoverage(i);
        if(flags==previous[i])continue;
        previous[i]=flags;
        char line[320]{};
        const int n=std::snprintf(line,sizeof(line),
            "camera_coverage routine=%u flags=%u angular=%u scalar_only=%u mouse_time_native=%u mouse_projection_native=%u "
            "external_scalar=%u conflict=%u suspended=%u experimental=%u degraded=%u\r\n",
            i,flags,static_cast<unsigned>((flags&CameraAngularNormalized)!=0),static_cast<unsigned>((flags&CameraScalarOnly)!=0),
            static_cast<unsigned>((flags&CameraTemporalNative)!=0),static_cast<unsigned>((flags&CameraProjectionNative)!=0),
            static_cast<unsigned>((flags&CameraExternalScalar)!=0),static_cast<unsigned>((flags&CameraConflict)!=0),
            static_cast<unsigned>((flags&CameraSuspended)!=0),static_cast<unsigned>((flags&CameraExperimental)!=0),
            static_cast<unsigned>((flags&CameraDegraded)!=0));
        if(!out.WriteLine(line,n))return false;
    }
    return true;
}
unsigned WINAPI Writer(LPVOID context) noexcept {
    auto& out=*static_cast<WriterOutput*>(context);
    const DWORD cadence=out.policy.Has(DiagnosticCategory::CameraSamples)?100u:1000u;
    for(;;){
        Sleep(cadence);
        detail::DrainDiagnosticsWhile(&Sink,&out);
        if(EffectiveRuntimeDiagnostics().phase!=DiagnosticPhase::Running||
           !WriteLatency(out)||!WriteCameraTraces(out)||!WriteCameraCoverage(out))break;
    }
    out.Close();
    return 0;
}
HANDLE Open(const wchar_t* path) noexcept {
    return CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
}
HANDLE OpenLog(const wchar_t* preferred) noexcept {
    const HANDLE file=preferred?Open(preferred):INVALID_HANDLE_VALUE;
    if(file!=INVALID_HANDLE_VALUE)return file;
    const std::unique_ptr<wchar_t[]> paths(new(std::nothrow) wchar_t[kPathCapacity*2]{});
    if(!paths)return INVALID_HANDLE_VALUE;
    wchar_t* temp=paths.get();
    const DWORD n=GetTempPathW(kPathCapacity,temp);
    if(!n||n>=kPathCapacity)return INVALID_HANDLE_VALUE;
    wchar_t* fallback=temp+kPathCapacity;
    const int length=swprintf_s(fallback,kPathCapacity,L"%lsModernInputFix-%lu.log",temp,static_cast<unsigned long>(GetCurrentProcessId()));
    return length>0&&static_cast<DWORD>(length)<kPathCapacity?Open(fallback):INVALID_HANDLE_VALUE;
}
bool WriteHeader(WriterOutput& out,const Settings& s) noexcept {
    OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize=sizeof(version);
    using VersionFn=LONG(WINAPI*)(OSVERSIONINFOW*);
    const HMODULE ntdll=GetModuleHandleW(L"ntdll.dll");
    const FARPROC versionAddress=ntdll?GetProcAddress(ntdll,"RtlGetVersion"):nullptr;
    VersionFn getVersion=nullptr;
    // Preserve the Win32 function pointer representation across the untyped export.
    static_assert(sizeof(getVersion)==sizeof(versionAddress),"Windows function pointer size");
    std::memcpy(&getVersion,&versionAddress,sizeof(getVersion));
    char windows[64]="unavailable";
    if(getVersion&&getVersion(&version)==0)
        std::snprintf(windows,sizeof(windows),"%lu.%lu.%lu",static_cast<unsigned long>(version.dwMajorVersion),
            static_cast<unsigned long>(version.dwMinorVersion),static_cast<unsigned long>(version.dwBuildNumber));
    char header[1024]{};
    const int n=std::snprintf(header,sizeof(header),
        "ModernInputFix " PLUGIN_VERSION "; base HighPollingRateFix 1.0.7\r\narch=%u Windows=%s\r\n"
        "target=SA-MP/GTA-SA-1.0-US; module states follow in events\r\n"
        "requested: enabled=%u raw=%u batch=%u latch=%u hotplug=%u dpi_auto=%u focus=%u stuck=%u cursor_position=%u "
        "cursor_clip=%u overlays=%u safe_fallback=%u debug=%u errors=%u stats=%u latency_stats=%u camera_samples=%u\r\n"
        "effective_on_writer_start: verbose=%u errors=%u stats=%u histograms=%u camera_trace=%u\r\n"
        "sensitivity: enabled=%u fix_axis=%u link=%u preserve=%u x=%.6g y=%.6g; experimental, effective state follows\r\n",
        static_cast<unsigned>(sizeof(void*)*8),windows,static_cast<unsigned>(s.enabled),static_cast<unsigned>(s.rawInput),
        static_cast<unsigned>(s.bufferedInput),static_cast<unsigned>(s.buttonLatch),static_cast<unsigned>(s.hotPlugSupport),
        static_cast<unsigned>(s.dpi),static_cast<unsigned>(s.fixAltTab),static_cast<unsigned>(s.fixStuckButtons),
        static_cast<unsigned>(s.fixCursorPosition),static_cast<unsigned>(s.fixCursorClip),static_cast<unsigned>(s.overlaySupport),
        static_cast<unsigned>(s.safeFallback),static_cast<unsigned>(s.debug),static_cast<unsigned>(s.logErrors),
        static_cast<unsigned>(s.logInputStatistics),static_cast<unsigned>(s.logLatencyStatistics),static_cast<unsigned>(s.logCameraSamples),
        static_cast<unsigned>(out.policy.Has(DiagnosticCategory::Verbose)),static_cast<unsigned>(out.policy.Has(DiagnosticCategory::Errors)),
        static_cast<unsigned>(out.policy.Has(DiagnosticCategory::InputStatistics)),static_cast<unsigned>(out.policy.Has(DiagnosticCategory::LatencyStatistics)),
        static_cast<unsigned>(out.policy.Has(DiagnosticCategory::CameraSamples)),static_cast<unsigned>(s.sensitivity),
        static_cast<unsigned>(s.fixAxisImbalance),static_cast<unsigned>(s.linkAxes),static_cast<unsigned>(s.preserveGameSensitivity),
        s.sensitivityX,s.sensitivityY);
    if(n<=0||static_cast<std::size_t>(n)>=sizeof(header))
        return out.Stop(DiagnosticPhase::HeaderFailed,"ModernInputFix: log header formatting failed\n");
    return out.Write(header,static_cast<DWORD>(n),true);
}
} // namespace

bool StartDiagnostics(const wchar_t* preferred,const Settings& settings) noexcept {
    if(!detail::BeginDiagnostics()){
        const auto phase=EffectiveRuntimeDiagnostics().phase;
        return phase==DiagnosticPhase::Disabled||phase==DiagnosticPhase::Running;
    }
    const unsigned categories=RequestedCategories(settings);
    if(!categories){
        detail::PublishDiagnostics(DiagnosticPhase::Disabled);
        return true;
    }
    output.policy={DiagnosticPhase::Running,categories};
    output.file=OpenLog(preferred);
    if(output.file==INVALID_HANDLE_VALUE)
        return output.Stop(DiagnosticPhase::OpenFailed,"ModernInputFix: diagnostics unavailable\n");
    if(!WriteHeader(output,settings)){
        output.Close();
        return false;
    }
    detail::DrainDiagnosticsWhile(&Sink,&output);
    if(EffectiveRuntimeDiagnostics().phase!=DiagnosticPhase::Starting){
        output.Close();
        return false;
    }
    // Only bootstrap may start diagnostics, before hooks and input producers.
    // The child may exit before _beginthreadex returns, so publish beforehand.
    detail::PublishDiagnostics(DiagnosticPhase::Running,categories);
    const auto thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,&Writer,&output,0,nullptr));
    if(!thread){
        output.Stop(DiagnosticPhase::ThreadFailed,"ModernInputFix: diagnostic thread failed\n");
        output.Close();
        return false;
    }
    if(!CloseHandle(thread))Record(Event::CleanupFailed,GetLastError());
    return true;
}
bool StartDiagnostics(const wchar_t* preferred,bool verbose,bool errors) noexcept {
    Settings settings=ActiveSettings();
    // The legacy flag represented debug or input statistics. Keep the real
    // debug request distinct when the caller already published its Settings.
    settings.logCameraSamples=settings.logCameraSamples&&settings.debug;
    settings.debug=verbose;
    settings.logErrors=errors;
    return StartDiagnostics(preferred,settings);
}
} // namespace mif
