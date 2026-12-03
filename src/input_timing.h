#pragma once
#include "clock.h"
#include "config.h"
#include "latency_metrics.h"
namespace mif {
inline LONGLONG InputTimestamp() noexcept {
    LONGLONG now=0;
    // Zero requests only the counter; the duration result is intentionally absent.
    if(ActiveSettings().logInputStatistics || ActiveSettings().logLatencyStatistics)inputclock::MicrosSince(0,&now);
    return now;
}
inline void RecordInputDuration(LatencyMetric metric,LONGLONG start) noexcept {
    if(!start)return;
    LONGLONG now=0;const auto elapsed=inputclock::MicrosSince(start,&now);
    if(elapsed>=0)InputLatency(metric).Record(elapsed>UINT_MAX?UINT_MAX:static_cast<unsigned>(elapsed));
}
class InputTimingScope {
    LatencyMetric metric_;LONGLONG started_;
public:
    explicit InputTimingScope(LatencyMetric metric) noexcept:metric_(metric),started_(InputTimestamp()){}
    ~InputTimingScope(){RecordInputDuration(metric_,started_);}
    LONGLONG Started() const noexcept {return started_;}
    InputTimingScope(const InputTimingScope&)=delete;
    InputTimingScope& operator=(const InputTimingScope&)=delete;
};
} // namespace mif
