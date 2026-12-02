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
enum class SensitivityRefresh { Invalid, Unchanged, Changed };
// Caches immutable source values, never feeds a previously scaled target back
// into CalculateSensitivity. A new setting/reference invalidates the cache.
class SensitivityTracker {
    bool valid_=false,already_=false,fix_=false,linked_=false;
    double x_=0,y_=0,multX_=0,multY_=0;
    SensitivityTargets targets_{};
public:
    SensitivityRefresh Refresh(const Settings&,double,double,bool,SensitivityTargets&) noexcept;
};
void ConfigureSensitivity(const Settings &settings) noexcept;
void UpdateSensitivity() noexcept;
void SuspendDynamicSensitivity() noexcept;
SensitivityState CurrentSensitivityState() noexcept;
// Orthogonal evidence/activation flags; native-invariant describes only the
// verified direct mouse arithmetic, not all camera motion or native testing.
enum CameraCoverage : unsigned {
    CameraScalarOnly=1, CameraAngularNormalized=2, CameraTemporalNative=4,
    CameraProjectionNative=8, CameraExternalScalar=16, CameraConflict=32,
    CameraSuspended=64, CameraExperimental=128, CameraDegraded=256
};
unsigned CurrentCameraCoverage(unsigned routine) noexcept;
} // namespace mif
