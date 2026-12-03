#include "logger.h"
#include "version.h"
#include "config.h"
#include <windows.h>
#include <process.h>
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
    case Event::DiscardedReports:case Event::ProcessingMicros:case Event::ProcessingSamples:
    case Event::AccumulatedX:case Event::AccumulatedY:case Event::ConsumedX:case Event::ConsumedY:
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
unsigned WINAPI Writer(LPVOID) {
    for(;;) { Sleep(1000);DrainDiagnostics(&Sink,nullptr);if(writtenBytes>=kMaxLogBytes) break; }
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
