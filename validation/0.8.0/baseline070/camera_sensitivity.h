#pragma once
#include "sensitivity_fix.h"
namespace mif {
// These are routine identities, not guessed global camera-mode categories.
// Source-reversed formulas at 0x50EB70 and 0x511B50 use (-3, +4) * FOV/80.
// Other three documented scalar sites retain their 0.6 behavior until reversed.
enum class CameraPath : unsigned { ScalarOnly, FirstPersonPed, Rocket };
inline bool CalculateCameraSensitivity(const Settings& s,double x,double y,bool scalarCorrected,
                                      CameraPath path,SensitivityTargets& targets) noexcept {
    SensitivityTargets next;
    if(!CalculateSensitivity(s,x,y,scalarCorrected,next))return false;
    if(s.fixAxisImbalance && path!=CameraPath::ScalarOnly){
        // Preserve horizontal angular reference; 4 * (H * 3/4) == 3 * H.
        // The correction belongs to these float camera operands, never raw counts.
        next.y *= 3.0/4.0;
    }
    targets=next;return true;
}
} // namespace mif
