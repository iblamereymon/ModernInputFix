#include "sensitivity_fix.h"
#include <cmath>
#include <limits>
#include <cstdio>
int main() {
    mif::Settings s;
    s.sensitivity = true;
    mif::SensitivityTargets result{};
    if (!mif::CalculateSensitivity(s, 0.0025, 0.0015, false, result) ||
        std::abs(result.x - 0.0025) > 1e-9 || std::abs(result.y - 0.0025) > 1e-9)
        return 1;
    s.sensitivityX = 0.5;
    s.sensitivityY = 2;
    s.linkAxes = false;
    if (!mif::CalculateSensitivity(s, 0.0025, 0.0015, false, result) ||
        std::abs(result.x - 0.00125) > 1e-9 || std::abs(result.y - 0.005) > 1e-9)
        return 1;
    s.fixAxisImbalance = false;
    if (!mif::CalculateSensitivity(s, 0.0025, 0.0015, false, result) ||
        std::abs(result.y - 0.003) > 1e-9)
        return 1;
    if (!mif::CalculateSensitivity(s, 0.0025, 0.0015, true, result) ||
        std::abs(result.y - 0.005) > 1e-9)
        return 1;
    s.linkAxes = true;
    if (!mif::CalculateSensitivity(s, 0.0025, 0.0015, false, result) ||
        std::abs(result.y - 0.00075) > 1e-9)
        return 1;
    s.sensitivityX = (std::numeric_limits<double>::quiet_NaN)();
    if (mif::CalculateSensitivity(s, 0.0025, 0.0015, false, result))
        return 1;
    std::puts("PASS: neutral native scalar, independent/linked multipliers, existing correction "
              "and nonfinite rejection");
}
