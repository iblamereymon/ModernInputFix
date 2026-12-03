#pragma once
#include "sensitivity_fix.h"
namespace mif {
// These are routine identities, not guessed global camera-mode categories.
// Fixed mouse branches; selection requires a matching local instruction contract.
enum class CameraPath : unsigned { ScalarOnly, FirstPersonPed, Rocket, FollowPed, M16, AimWeapon };
struct CameraGain { double x, y; };
namespace detail {
// Compute from immutable references and validate only the final cell targets.
// verticalScale is the proven routine coefficient, not a user multiplier.
bool CalculateSensitivityTargets(const Settings&, double, double, bool, double,
                                 SensitivityTargets&) noexcept;
}
constexpr CameraGain CameraCoefficients(CameraPath path) noexcept {
    switch(path){
    case CameraPath::FirstPersonPed:case CameraPath::Rocket:return {3,4};
    case CameraPath::FollowPed:case CameraPath::AimWeapon:return {2.5,4};
    case CameraPath::M16:return {3,3};
    case CameraPath::ScalarOnly:return {1,1};
    }
    return {1,1};
}
inline bool CalculateCameraSensitivity(const Settings& s,double x,double y,bool scalarCorrected,
                                      CameraPath path,SensitivityTargets& targets) noexcept {
    const auto gain = CameraCoefficients(path);
    const double verticalScale = s.fixAxisImbalance ? gain.x / gain.y : 1.0;
    return detail::CalculateSensitivityTargets(s, x, y, scalarCorrected, verticalScale, targets);
}
} // namespace mif
