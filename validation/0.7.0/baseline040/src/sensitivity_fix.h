#pragma once
#include "config.h"
namespace mif {
struct SensitivityTargets {
    double x = 0, y = 0;
};
enum class SensitivityState : unsigned {
    Disabled,
    Pending,
    Active,
    AlreadyCorrected,
    Conflict,
    Unavailable,
    Suspended,
    Degraded
};
bool CalculateSensitivity(const Settings &settings, double horizontal, double vertical,
                          bool alreadyCorrected, SensitivityTargets &result) noexcept;
void ConfigureSensitivity(const Settings &settings) noexcept;
void UpdateSensitivity() noexcept;
void SuspendDynamicSensitivity() noexcept;
SensitivityState CurrentSensitivityState() noexcept;
} // namespace mif
