#pragma once
#include <string_view>
namespace mif {
struct Settings {
    bool enabled = true, rawInput = true, debug = false, logErrors = true;
    bool lowLatencyMode=true,logLatencyStatistics=false;
    bool bufferedInput=false,buttonLatch=true,hotPlugSupport=true;
    bool sensitivity=false,fixAxisImbalance=true,linkAxes=true,preserveGameSensitivity=true;
    double sensitivityX=1.0,sensitivityY=1.0;
    bool dpi=true,fixAltTab=true,fixStuckButtons=true,fixCursorPosition=true,fixCursorClip=true;
    bool overlaySupport=true,safeFallback=true,logInputStatistics=false,logCameraSamples=false;
    bool schemaSupported = true;
    unsigned issues = 0, invalidValues = 0, unknownKeys = 0, duplicateKeys = 0, malformedLines = 0;
};
// Publish once during bootstrap, before hooks/capture are release-published.
namespace detail { inline Settings activeSettings{}; }
inline const Settings& ActiveSettings() noexcept { return detail::activeSettings; }
inline void PublishSettings(const Settings& value) noexcept { detail::activeSettings=value; }
constexpr unsigned kMaxConfigBytes = 65536;
Settings ParseSettings(std::string_view text) noexcept;
}
