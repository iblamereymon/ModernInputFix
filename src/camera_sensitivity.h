#pragma once
#include "sensitivity_fix.h"
namespace mif {
// These are routine identities, not guessed global camera-mode categories.
// Fixed mouse branches; selection requires a matching local instruction contract.
enum class CameraPath : unsigned { ScalarOnly, FirstPersonPed, Rocket, FollowPed, M16, AimWeapon };
struct CameraGain { double x, y; };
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
    SensitivityTargets next;
    if(!CalculateSensitivity(s,x,y,scalarCorrected,next))return false;
    if(s.fixAxisImbalance && path!=CameraPath::ScalarOnly){
        const auto gain=CameraCoefficients(path);
        next.y *= gain.x/gain.y;
    }
    targets=next;return true;
}
} // namespace mif
