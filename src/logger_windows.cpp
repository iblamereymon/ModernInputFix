#include "logger.h"
#include "version.h"
#include "config.h"
#include "latency_metrics.h"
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
namespace {
constexpr DWORD kMaxLogBytes=1024*1024,kPathCapacity=32768;
HANDLE output=INVALID_HANDLE_VALUE;
DWORD writtenBytes=0;
bool verboseLog=false,errorLog=true;
bool Essential(Event e) noexcept {
    return e==Event::HookExportReady||e==Event::HookCreateAReady||e==Event::HookCreateWReady||
           e==Event::DirectInputIntercepted||e==Event::ProxyCreated||e==Event::ProxyReadFirst||e==Event::ProxyMovementFirst||e==Event::RawReportFirst;
}
bool IsError(Event e) noexcept {
    if(Essential(e))return false;
    switch(e){case Event::Startup:case Event::Disabled:case Event::HookEnabled:case Event::RawReady:
    case Event::DpiState:case Event::RawMode:case Event::SensitivityState:case Event::DeviceArrived:case Event::DeviceRemoved:
    case Event::OverlayObserverResync:case Event::BackgroundReportDiscarded:
    case Event::DuplicateArrival:case Event::RegistrationYield:case Event::RegistrationApplied:
    case Event::ProxyDestroyed:case Event::ProxyAcquired:case Event::ProxyUnacquired:case Event::ProxyReads:
    case Event::ProxyButtons:case Event::ActiveConsumers:case Event::FocusTransition:
    case Event::BufferedReports:case Event::BufferedBatches:case Event::NonMouseReports:
    case Event::ProcessingMicros:case Event::ProcessingSamples:
    case Event::AccumulatedX:case Event::AccumulatedY:case Event::ConsumedX:case Event::ConsumedY:
    case Event::RawWakeups:case Event::FocusTimerTicks:
    case Event::InputReports:case Event::InputRate:case Event::IndividualReads:case Event::BufferedReads:return false;
    default:return true;}
}
bool Write(const char* text,DWORD n) noexcept {
    if(n>kMaxLogBytes-writtenBytes) return false;
    DWORD written=0;
    if(!WriteFile(output,text,n,&written,nullptr) || written!=n) return false;
    writtenBytes+=written;return true;
}
void Sink(Event e,unsigned count,unsigned code,void*) noexcept {
    if(IsError(e) && !errorLog) return;
    if(!IsError(e) && !verboseLog && !Essential(e) && e!=Event::HookEnabled && e!=Event::RawReady && e!=Event::Disabled && e!=Event::DpiState && e!=Event::RawMode && e!=Event::SensitivityState) return;
    char line[192]{};
    const int n=std::snprintf(line,sizeof(line),"uptime_ms=%llu event=%s count=%u last_code=%u\r\n",static_cast<unsigned long long>(GetTickCount64()),EventName(e),count,code);
    if(n>0 && static_cast<std::size_t>(n)<sizeof(line) && !Write(line,static_cast<DWORD>(n))) writtenBytes=kMaxLogBytes;
}
void WriteLatency() noexcept {
    if(!verboseLog||!(ActiveSettings().logInputStatistics||ActiveSettings().logLatencyStatistics))return;
    static std::array<std::uint64_t,static_cast<unsigned>(LatencyMetric::Count)> previous{};
    for(unsigned i=0;i<previous.size();++i){
        const auto metric=static_cast<LatencyMetric>(i);const auto s=InputLatency(metric).Snapshot();
        if(!s.count||s.count==previous[i])continue;
        previous[i]=s.count;
        char line[384]{};
        const double mean=s.sumSaturated?-1.0:static_cast<double>(s.sumUs)/static_cast<double>(s.count);
        const int n=std::snprintf(line,sizeof(line),"uptime_ms=%llu metric=%s cumulative_count=%llu mean_us=%.3f median_upper_us=%u p95_upper_us=%u p99_upper_us=%u p999_upper_us=%u p999_available=%u max_us=%u sum_saturated=%u live_snapshot=1\r\n",
            static_cast<unsigned long long>(GetTickCount64()),LatencyName(metric),static_cast<unsigned long long>(s.count),mean,
            s.PercentileUpper(50),s.PercentileUpper(95),s.PercentileUpper(99),s.count>=1000?s.PercentileUpperPermille(999):0,s.count>=1000?1u:0u,s.maximumUs,s.sumSaturated?1u:0u);
        if(n>0&&static_cast<std::size_t>(n)<sizeof(line)&&!Write(line,static_cast<DWORD>(n)))writtenBytes=kMaxLogBytes;
    }
}
void WriteCameraTraces() noexcept {
    if(!verboseLog||!ActiveSettings().logCameraSamples)return;
#if defined(_WIN32) && !defined(MIF_HOST_TESTING)
    static bool frequencyWritten=false;
    if(!frequencyWritten){LARGE_INTEGER frequency{};
        if(QueryPerformanceFrequency(&frequency)){char line[128]{};const int n=std::snprintf(line,sizeof(line),"camera_trace qpc_frequency_hz=%lld\r\n",static_cast<long long>(frequency.QuadPart));
            if(n>0&&static_cast<std::size_t>(n)<sizeof(line)){Write(line,static_cast<DWORD>(n));}
            frequencyWritten=true;}
    }
#endif
    std::array<CameraTrace,1024> traces;
    const auto count=DrainCameraTraces(traces.data(),traces.size());
    for(std::size_t i=0;i<count;++i){const auto& t=traces[i];char line[384]{};
        const int n=std::snprintf(line,sizeof(line),"camera_sample qpc=%lld consumer=%u dx=%ld dy=%ld cam=%u mode=%u yaw_rad=%.7f pitch_rad=%.7f fov_deg=%.5f aspect=%.6f timestep=%.6f seq=%llu phase=directinput_delivery\r\n",
            static_cast<long long>(t.qpc),t.consumer,static_cast<long>(t.x),static_cast<long>(t.y),t.camera.index,t.camera.mode,
            static_cast<double>(t.camera.yaw),static_cast<double>(t.camera.pitch),static_cast<double>(t.camera.fov),static_cast<double>(t.camera.aspect),static_cast<double>(t.camera.timeStep),static_cast<unsigned long long>(t.sequence));
        if(n>0&&static_cast<std::size_t>(n)<sizeof(line)&&!Write(line,static_cast<DWORD>(n)))writtenBytes=kMaxLogBytes;
    }
}
void WriteCameraCoverage() noexcept {
    if(!verboseLog)return;
    static std::array<unsigned,5> previous{};
    for(unsigned i=0;i<previous.size();++i){
        const auto flags=CurrentCameraCoverage(i);if(flags==previous[i])continue;previous[i]=flags;
        char line[320]{};
        const int n=std::snprintf(line,sizeof(line),
            "camera_coverage routine=%u flags=%u angular=%u scalar_only=%u mouse_time_native=%u mouse_projection_native=%u external_scalar=%u conflict=%u suspended=%u experimental=%u degraded=%u\r\n",
            i,flags,(flags&CameraAngularNormalized)!=0,(flags&CameraScalarOnly)!=0,
            (flags&CameraTemporalNative)!=0,(flags&CameraProjectionNative)!=0,(flags&CameraExternalScalar)!=0,
            (flags&CameraConflict)!=0,(flags&CameraSuspended)!=0,(flags&CameraExperimental)!=0,(flags&CameraDegraded)!=0);
        if(n>0&&static_cast<std::size_t>(n)<sizeof(line)&&!Write(line,static_cast<DWORD>(n)))writtenBytes=kMaxLogBytes;
    }
}
unsigned WINAPI Writer(LPVOID) {
    for(;;) { Sleep(ActiveSettings().logCameraSamples?100u:1000u);DrainDiagnostics(&Sink,nullptr);WriteLatency();WriteCameraTraces();WriteCameraCoverage();if(writtenBytes>=kMaxLogBytes) break; }
    if(!CloseHandle(output)) OutputDebugStringA("ModernInputFix: log close failed\n");
    return 0;
}
HANDLE Open(const wchar_t* path) noexcept { return CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr); }
}
bool StartDiagnostics(const wchar_t* preferred,bool verbose,bool errors) noexcept {
    if(!verbose && !errors) return true;
    verboseLog=verbose;errorLog=errors;
    if(preferred) output=Open(preferred);
    if(output==INVALID_HANDLE_VALUE) {
        const std::unique_ptr<wchar_t[]> paths(new(std::nothrow) wchar_t[kPathCapacity*2]{});
        wchar_t* temp=paths.get();
        const DWORD n=temp?GetTempPathW(kPathCapacity,temp):0;
        if(n && n<kPathCapacity) {
            wchar_t* fallback=paths.get()+kPathCapacity;
            const int length=swprintf_s(fallback,kPathCapacity,L"%lsModernInputFix-%lu.log",temp,static_cast<unsigned long>(GetCurrentProcessId()));
            if(length>0 && static_cast<DWORD>(length)<kPathCapacity) output=Open(fallback);
        }
    }
    if(output==INVALID_HANDLE_VALUE) { OutputDebugStringA("ModernInputFix: diagnostics unavailable\n");return false; }
    OSVERSIONINFOW version{};version.dwOSVersionInfoSize=sizeof(version);
    using VersionFn=LONG(WINAPI*)(OSVERSIONINFOW*);
    const HMODULE ntdll=GetModuleHandleW(L"ntdll.dll");
    const FARPROC versionAddress=ntdll?GetProcAddress(ntdll,"RtlGetVersion"):nullptr;
    VersionFn getVersion=nullptr;
    // GetProcAddress returns an untyped Windows function pointer. Copy its
    // representation without an incompatible-function-type cast (GCC -Wextra).
    static_assert(sizeof(getVersion)==sizeof(versionAddress), "Windows function pointer size");
    std::memcpy(&getVersion,&versionAddress,sizeof(getVersion));
    char header[1024]{};int n=0;
    if(getVersion && getVersion(&version)==0) n=std::snprintf(header,sizeof(header),"ModernInputFix " PLUGIN_VERSION "; base HighPollingRateFix 1.0.7\r\narch=%u Windows=%lu.%lu.%lu\r\ntarget=SA-MP/GTA-SA-1.0-US; module states follow in events\r\n",static_cast<unsigned>(sizeof(void*)*8),static_cast<unsigned long>(version.dwMajorVersion),static_cast<unsigned long>(version.dwMinorVersion),static_cast<unsigned long>(version.dwBuildNumber));
    else n=std::snprintf(header,sizeof(header),"ModernInputFix " PLUGIN_VERSION "; base HighPollingRateFix 1.0.7\r\narch=%u Windows=unavailable\r\ntarget=SA-MP/GTA-SA-1.0-US; module states follow in events\r\n",static_cast<unsigned>(sizeof(void*)*8));
    if(n>0&&static_cast<std::size_t>(n)<sizeof(header)){
        const auto& s=ActiveSettings();const int extra=std::snprintf(header+n,sizeof(header)-static_cast<std::size_t>(n),
            "requested: enabled=%u raw=%u batch=%u latch=%u hotplug=%u dpi_auto=%u focus=%u stuck=%u cursor_position=%u cursor_clip=%u overlays=%u safe_fallback=%u stats=%u\r\nsensitivity: enabled=%u fix_axis=%u link=%u preserve=%u x=%.6g y=%.6g; experimental, effective state follows\r\n",
            static_cast<unsigned>(s.enabled),static_cast<unsigned>(s.rawInput),static_cast<unsigned>(s.bufferedInput),static_cast<unsigned>(s.buttonLatch),static_cast<unsigned>(s.hotPlugSupport),static_cast<unsigned>(s.dpi),static_cast<unsigned>(s.fixAltTab),static_cast<unsigned>(s.fixStuckButtons),static_cast<unsigned>(s.fixCursorPosition),static_cast<unsigned>(s.fixCursorClip),static_cast<unsigned>(s.overlaySupport),static_cast<unsigned>(s.safeFallback),static_cast<unsigned>(s.logInputStatistics),static_cast<unsigned>(s.sensitivity),static_cast<unsigned>(s.fixAxisImbalance),static_cast<unsigned>(s.linkAxes),static_cast<unsigned>(s.preserveGameSensitivity),s.sensitivityX,s.sensitivityY);
        if(extra<=0||static_cast<std::size_t>(extra)>=sizeof(header)-static_cast<std::size_t>(n))n=-1;else n+=extra;
    }
    if(n<=0 || static_cast<std::size_t>(n)>=sizeof(header) || !Write(header,static_cast<DWORD>(n))) {
        if(!CloseHandle(output)) OutputDebugStringA("ModernInputFix: log close failed\n");
        output=INVALID_HANDLE_VALUE;return false;
    }
    DrainDiagnostics(&Sink,nullptr);
    HANDLE thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,&Writer,nullptr,0,nullptr));
    if(!thread) {
        if(!CloseHandle(output)) OutputDebugStringA("ModernInputFix: log close failed\n");
        output=INVALID_HANDLE_VALUE;OutputDebugStringA("ModernInputFix: diagnostic thread failed\n");return false;
    }
    if(!CloseHandle(thread)) Record(Event::CleanupFailed,GetLastError());
    return true;
}
}
