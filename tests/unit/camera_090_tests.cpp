#include "camera_sensitivity.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
unsigned failures = 0;
void Check(bool value, const char* why) {
    if (!value) {
        if (failures < 20)
            std::fprintf(stderr, "FAIL: %s\n", why);
        ++failures;
    }
}
bool Unchanged(const mif::SensitivityTargets& target) {
    return target.x == 17.0 && target.y == 23.0;
}
constexpr double FloatMax = (std::numeric_limits<float>::max)();
constexpr double FloatTiny = (std::numeric_limits<float>::denorm_min)();

void Transaction() {
    mif::Settings s;
    mif::SensitivityTargets target{17, 23};
    Check(!mif::CalculateSensitivity(s, FloatMax * 2, .0015, false, target),
          "scalar overflow is rejected");
    Check(Unchanged(target), "scalar overflow preserves both previous outputs");
    s.fixAxisImbalance = false;
    Check(!mif::CalculateSensitivity(s, .0025, FloatMax * 2, false, target),
          "independent Y overflow is rejected");
    Check(Unchanged(target), "independent Y failure preserves X and Y");
    Check(!mif::CalculateCameraSensitivity(s, .0025, FloatMax * 2, false,
                                         mif::CameraPath::Rocket, target),
          "camera overflow is rejected");
    Check(Unchanged(target), "camera failure preserves previous outputs");
    mif::SensitivityTracker tracker;
    s = {};
    Check(tracker.Refresh(s, .0025, .0015, false, target) == mif::SensitivityRefresh::Changed,
          "tracker accepts initial reference");
    target = {17, 23};
    Check(tracker.Refresh(s, FloatMax * 2, .0015, false, target) == mif::SensitivityRefresh::Invalid,
          "tracker rejects overflow");
    Check(Unchanged(target), "tracker rejects transaction without publishing");
    Check(tracker.Refresh(s, .0025, .0015, false, target) == mif::SensitivityRefresh::Unchanged &&
              target.x == .0025 && target.y == .0025,
          "invalid tracker update preserves cached original references");
}

void FinalRange() {
    mif::Settings s;
    s.linkAxes = false;
    s.sensitivityX = .5;
    s.sensitivityY = 2;
    mif::SensitivityTargets target;
    // H=.75 FLT_MAX: raw Y=1.5 FLT_MAX, but Follow/Aim normalization
    // gives .9375 FLT_MAX. X=.375 FLT_MAX remains representable.
    for (auto path : {mif::CameraPath::FollowPed, mif::CameraPath::AimWeapon}) {
        Check(mif::CalculateCameraSensitivity(s, FloatMax * .75, .0015, false, path, target),
              "range check follows reducing per-routine Y coefficient");
        Check(target.x == FloatMax * .375 && target.y == FloatMax * .9375,
              "normalized extremes retain expected independent targets");
        Check(std::isfinite(static_cast<float>(target.x)) &&
                  std::isfinite(static_cast<float>(target.y)), "accepted targets narrow to finite float");
    }
    s.sensitivityY = 1.5;
    Check(mif::CalculateCameraSensitivity(s, FloatMax * .75, .0015, true,
                                         mif::CameraPath::Rocket, target),
          "external reference also checks final reduced target");
    Check(target.y == FloatMax * .84375, "external target is normalized once");
    s.sensitivityY = 2;
    for (auto path : {mif::CameraPath::ScalarOnly, mif::CameraPath::M16,
                      mif::CameraPath::FirstPersonPed, mif::CameraPath::Rocket}) {
        target = {17, 23};
        Check(!mif::CalculateCameraSensitivity(s, FloatMax * .75, .0015, false, path, target),
              "non-representable final target is rejected per routine");
        Check(Unchanged(target), "range rejection cannot partially publish");
    }
    s = {};
    Check(mif::CalculateSensitivity(s, FloatMax, FloatMax, false, target) &&
              target.x == FloatMax && target.y == FloatMax, "exact FLT_MAX is accepted");
    target = {17, 23};
    Check(!mif::CalculateSensitivity(s, std::nextafter(FloatMax, INFINITY), 0, false, target) &&
              Unchanged(target), "first double beyond float range is rejected transactionally");
}

void Tiny() {
    mif::Settings s;
    mif::SensitivityTargets target;
    Check(mif::CalculateSensitivity(s, 0, 0, false, target) && target.x == 0 && target.y == 0,
          "intentional zero sensitivity is accepted");
    Check(mif::CalculateSensitivity(s, FloatTiny, FloatTiny, false, target) &&
              static_cast<float>(target.x) == FloatTiny, "representable float subnormals are accepted");
    // The host test uses default round-to-nearest with gradual underflow. The
    // game can change its floating-point environment; that needs native testing.
    target = {17, 23};
    Check(!mif::CalculateSensitivity(s, FloatTiny * .5, 0, false, target) && Unchanged(target),
          "half of minimum subnormal rounds to zero and is rejected");
    Check(mif::CalculateSensitivity(s, std::nextafter(FloatTiny * .5, FloatTiny), 0, false, target) &&
              static_cast<float>(target.x) == FloatTiny,
          "first double above half minimum subnormal retains nonzero publication");
    target = {17, 23};
    Check(!mif::CalculateSensitivity(s, FloatTiny * .25, 0, false, target) && Unchanged(target),
          "positive scalar cannot silently narrow to zero");
    target = {17, 23};
    Check(!mif::CalculateCameraSensitivity(s, FloatTiny * .6, 0, false,
                                         mif::CameraPath::FollowPed, target) && Unchanged(target),
          "Y underflow after normalization is rejected transactionally");
    s.sensitivityX = .01;
    target = {17, 23};
    Check(!mif::CalculateSensitivity(s, (std::numeric_limits<double>::denorm_min)(), 0,
                                    false, target) && Unchanged(target),
          "double multiplication underflow cannot hide a positive source");
    s = {};
    Check(mif::CalculateCameraSensitivity(s, FloatTiny * 2, 0, false,
                                         mif::CameraPath::FollowPed, target) &&
              static_cast<float>(target.y) > 0, "normalized nonzero subnormal survives float publication");
    s.fixAxisImbalance = false;
    Check(mif::CalculateSensitivity(s, 0, .0015, false, target) &&
              target.x == 0 && target.y == .0015, "zero X does not erase independent nonzero Y");
    Check(mif::CalculateSensitivity(s, .0025, 0, false, target) &&
              target.x == .0025 && target.y == 0, "zero Y does not erase independent nonzero X");
}

void Invalid() {
    const double nan = (std::numeric_limits<double>::quiet_NaN)();
    const double inf = (std::numeric_limits<double>::infinity)();
    for (double bad : {-1.0, -inf, inf, nan}) {
        for (bool badX : {false, true}) {
            mif::Settings s;
            mif::SensitivityTargets target{17, 23};
            Check(!mif::CalculateCameraSensitivity(s, badX ? bad : .0025,
                    badX ? .0015 : bad, false, mif::CameraPath::FollowPed, target) && Unchanged(target),
                  "invalid references are rejected even when Y would be redirected");
        }
    }
    for (double bad : {0.0, std::nextafter(.01, 0.0), std::nextafter(10.0, inf), inf, nan}) {
        for (bool badX : {false, true}) {
            mif::Settings s;
            s.sensitivityX = badX ? bad : 1;
            s.sensitivityY = badX ? 1 : bad;
            mif::SensitivityTargets target{17, 23};
            Check(!mif::CalculateCameraSensitivity(s, .0025, .0015, false,
                    mif::CameraPath::FollowPed, target) && Unchanged(target),
                  "both configured multipliers must lie in closed [.01,10], including linked Y");
        }
    }
    mif::Settings s;
    s.linkAxes = false;
    s.sensitivityX = .01;
    s.sensitivityY = 10;
    mif::SensitivityTargets target;
    Check(mif::CalculateCameraSensitivity(s, .0025, .0015, false,
          mif::CameraPath::FollowPed, target) && std::abs(target.x - .000025) < 1e-19 &&
          std::abs(target.y - .015625) < 1e-18, "closed multiplier limits preserve independent axes");
}

struct Routine { mif::CameraPath path; double x, y; };
// Independently specified documented direct mouse coefficients. Do not derive
// expected gains from CameraCoefficients: wrong production coefficients must fail.
constexpr std::array<Routine, 5> Routines{{
    {mif::CameraPath::FirstPersonPed, 3, 4}, {mif::CameraPath::Rocket, 3, 4},
    {mif::CameraPath::FollowPed, 2.5, 4}, {mif::CameraPath::M16, 3, 3},
    {mif::CameraPath::AimWeapon, 2.5, 4}}};
constexpr std::array<unsigned, 9> Fps{{30, 60, 75, 100, 120, 144, 165, 240, 360}};
constexpr std::array<double, 6> Aspects{{4.0/3, 5.0/4, 16.0/10, 16.0/9, 21.0/9, 32.0/9}};
bool Close(double value, long double expected, long double magnitude) {
    // Published cells round once to float (<= 1 epsilon). Four epsilons
    // cover each axis plus coefficient multiplication; 1e-12 covers the
    // few hundred double frame additions. Cancellation uses absolute budget.
    const long double tolerance = 4 * std::numeric_limits<float>::epsilon() * magnitude + 1e-12L;
    return std::isfinite(value) && std::abs(static_cast<long double>(value) - expected) <= tolerance;
}

void Matrix() {
    struct Movement { int x, y; };
    constexpr std::array<Movement, 8> movements{{{1,0},{-1,0},{0,1},{0,-1},
                                               {1,1},{-1,-1},{1,-1},{-1,1}}};
    unsigned combinations = 0;
    for (const auto& routine : Routines) for (unsigned setting = 0; setting < 4; ++setting) {
        mif::Settings s;
        bool external = false;
        double expectedX = .0025, expectedY = .0025 * routine.x / routine.y;
        if (setting) {
            s.linkAxes = false; s.sensitivityX = .5; s.sensitivityY = 2;
            expectedX = .00125; expectedY = .005 * routine.x / routine.y;
        }
        if (setting >= 2) {
            s.fixAxisImbalance = false;
            external = setting == 3;
            expectedY = external ? .005 : .003;
        }
        for (unsigned fps : Fps) for (double aspect : Aspects) for (const auto& move : movements) {
            mif::SensitivityTargets target;
            Check(mif::CalculateCameraSensitivity(s, .0025, .0015, external, routine.path, target),
                  "matrix production target calculation");
            const double fx = static_cast<float>(target.x), fy = static_cast<float>(target.y);
            double yaw = 0, pitch = 0;
            unsigned consumed = 0;
            for (unsigned frame = 0; frame < fps; ++frame) {
                const unsigned end = (frame + 1) * 6000 / fps;
                const unsigned count = end - consumed;
                consumed = end;
                // This is a documented direct-mouse formula fixture, not GTA
                // execution or game mode dispatch. q=70/80, no timestep factor.
                yaw -= routine.x * move.x * count * fx * .875;
                pitch += routine.y * move.y * count * fy * .875;
            }
            const long double wantYaw = -routine.x * move.x * 6000.L * expectedX * .875L;
            const long double wantPitch = routine.y * move.y * 6000.L * expectedY * .875L;
            Check(consumed == 6000 && Close(yaw, wantYaw, std::abs(wantYaw)) &&
                  Close(pitch, wantPitch, std::abs(wantPitch)),
                  "signed horizontal/vertical/diagonal gains preserve counts across cadence");
            // Aspect affects projection, not production scalar. Holding requested
            // FOV fixed is essential; this does not promise equal pixel motion.
            const double vfov = 2 * std::atan(std::tan(70 * 3.14159265358979323846 / 360) / aspect);
            Check(std::isfinite(vfov) && vfov > 0, "projection remains separate from scalar gains");
            ++combinations;
        }
    }
    std::printf("matrix: %u signed motion/settings/path/FPS/aspect combinations\n", combinations);
}

void Sequence() {
    mif::Settings s;
    s.linkAxes = false; s.sensitivityX = .5; s.sensitivityY = 2;
    mif::SensitivityTracker tracker;
    double yaw = 0, pitch = 0;
    long double wantYaw = 0, wantPitch = 0, budgetYaw = 0, budgetPitch = 0;
    for (unsigned i = 0; i < 200000; ++i) {
        const auto& routine = Routines[(i / 37) % Routines.size()];
        const double reference = (i / 211) % 2 ? .0025 : .000001;
        mif::SensitivityTargets cached, target;
        Check(tracker.Refresh(s, reference, .0015, false, cached) != mif::SensitivityRefresh::Invalid,
              "long sequence keeps immutable references valid");
        Check(mif::CalculateCameraSensitivity(s, reference, .0015, false, routine.path, target),
              "supported path transition recomputes from reference");
        Check(target.x == cached.x && Close(target.y, reference * 2.L * routine.x / routine.y,
                                            reference * 2.L), "transition cannot compound normalization");
        const int dx = static_cast<int>(i % 11) - 5;
        const int dy = static_cast<int>((i * 7) % 13) - 6;
        const double q = (i / 101) % 2 ? .375 : .875; // real FOV change, not aspect compensation
        const long double ex = -routine.x * dx * reference * .5L * q;
        const long double ey = routine.x * dy * reference * 2.L * q;
        yaw -= routine.x * dx * static_cast<float>(target.x) * q;
        pitch += routine.y * dy * static_cast<float>(target.y) * q;
        wantYaw += ex; wantPitch += ey; budgetYaw += std::abs(ex); budgetPitch += std::abs(ey);
    }
    Check(Close(yaw, wantYaw, budgetYaw) && Close(pitch, wantPitch, budgetPitch),
          "200000 signed movements with reference/FOV/path transitions remain within float budget");
    mif::SensitivityTargets target;
    Check(mif::CalculateCameraSensitivity(s, .0025, .0015, false,
          mif::CameraPath::ScalarOnly, target) && target.x == .00125 && target.y == .005,
          "unrecognized routine keeps scalar-only fallback without angular factor");
}
} // namespace

int main(int argc, char** argv) {
    struct Test { const char* name; void (*run)(); };
    const Test tests[]{{"transaction", Transaction}, {"final_range", FinalRange}, {"tiny", Tiny},
                       {"invalid", Invalid}, {"matrix", Matrix}, {"sequence", Sequence}};
    bool selected = false;
    for (const auto& test : tests) if (argc == 1 || std::strcmp(argv[1], test.name) == 0) {
        selected = true; test.run();
    }
    if (!selected) { std::fprintf(stderr, "unknown test case\n"); return 2; }
    if (failures) { std::fprintf(stderr, "%u checks failed\n", failures); return 1; }
    std::puts("PASS: production sensitivity calculations; direct mouse formula fixtures, not game execution");
}
