#pragma once

#include "latency_metrics.h"
#include "logger.h"
#include <cstddef>

namespace mif::detail {
bool BeginDiagnostics() noexcept;
void PublishDiagnostics(DiagnosticPhase phase, unsigned categories=0) noexcept;
void DrainDiagnosticsWhile(DiagnosticOutput sink, void* context) noexcept;

struct LatencyOutputState {
    std::uint64_t count=0;
    unsigned sumUs=0, maximumUs=0;
    bool sumSaturated=false, binsSaturated=false, maxLowerBound=false;
};
int FormatLatencyRow(char* line, std::size_t capacity, std::uint64_t uptimeMs,
                     LatencyMetric metric, const LatencySnapshot& snapshot,
                     LatencyOutputState& previous) noexcept;
} // namespace mif::detail
