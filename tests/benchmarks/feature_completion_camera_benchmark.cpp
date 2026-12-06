// Win32 x86 laboratory with the same private executable fixture for both
// production source snapshots. The camera update itself uses real Win32 APIs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "camera_flow_contract.h"
#include "sensitivity_fix.h"
#include "../integration/windows_camera_fixture.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
using namespace cameraFixture;
constexpr unsigned kUnchangedSamples = 1001;

struct CameraSites {
    std::array<std::uintptr_t, 5> horizontal{};
    std::array<std::uint32_t, 5> xCells{}, yCells{};

    void VerifyInstallation() {
        Check(mif::CurrentSensitivityState() == mif::SensitivityState::Active, "all five fixture sites are active");
        for (unsigned i = 0; i < horizontal.size(); ++i) {
            const auto code = camera010::Fixture(i);
            const auto& routine = mif::cameraRoutines[i];
            mif::CameraOperandPlan plan;
            const auto read = [](std::uintptr_t address, float& value, void*) noexcept {
                std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
                return true;
            };
            Check(mif::AnalyzeCameraOperands(code.data(), code.size(), routine.entry, routine.verticalOperand - 2,
                    0xB6EC1C, 0xB6EC18, read, nullptr, plan), "independent fixture locates original operands");
            if (!plan.horizontal) return;
            horizontal[i] = plan.horizontal;
            xCells[i] = Lab::Word(plan.horizontal);
            yCells[i] = Lab::Word(routine.verticalOperand);
            Check(xCells[i] != 0xB6EC1C && yCells[i] != 0xB6EC18 &&
                (mif::CurrentCameraCoverage(i) & mif::CameraAngularNormalized), "production owns both redirects");
        }
    }

    void VerifyUnchanged() const {
        Check(mif::CurrentSensitivityState() == mif::SensitivityState::Active, "unchanged site remains active");
        for (unsigned i = 0; i < horizontal.size(); ++i) {
            Check(Lab::Word(horizontal[i]) == xCells[i] &&
                Lab::Word(mif::cameraRoutines[i].verticalOperand) == yCells[i], "unchanged update retains each redirect");
        }
    }

    void VerifyRetired(unsigned site, std::uint32_t vertical) const {
        Check((mif::CurrentCameraCoverage(site) & mif::CameraAngularNormalized) == 0 &&
            Lab::Word(horizontal[site]) == 0xB6EC1C &&
            Lab::Word(mif::cameraRoutines[site].verticalOperand) == vertical, "owned redirect retired and original/foreign word retained");
    }
};

template<typename Operation>
LONGLONG Ticks(Operation action) {
    LARGE_INTEGER begin{}, end{};
    const bool started = QueryPerformanceCounter(&begin) != FALSE;
    action();
    const bool ended = QueryPerformanceCounter(&end) != FALSE;
    Check(started && ended && end.QuadPart >= begin.QuadPart, "camera timer is monotonic");
    return end.QuadPart - begin.QuadPart;
}

int Measure(std::uint64_t nonce) {
    const Lab lab(nonce);
    if (!lab.Valid() || failures) return 1;
    mif::Settings settings;
    settings.sensitivity = true;
    mif::ConfigureSensitivity(settings);
    mif::UpdateSensitivity();

    CameraSites sites;
    sites.VerifyInstallation();
    if (failures) return 1;
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) return 1;
    for (unsigned i = 0; i < 20; ++i) mif::UpdateSensitivity();
    std::array<LONGLONG, kUnchangedSamples> samples{};
    for (auto& sample : samples) sample = Ticks([] { mif::UpdateSensitivity(); });
    sites.VerifyUnchanged();

    constexpr unsigned changed = 2;
    constexpr std::uint32_t foreign = 0xB6EC1C;
    Lab::Edit(mif::cameraRoutines[changed].verticalOperand, &foreign, sizeof(foreign));
    const auto retirement = Ticks([] { mif::UpdateSensitivity(); });
    sites.VerifyRetired(changed, foreign);
    for (unsigned i = 0; i < 5; ++i) if (i != changed)
        Check(Lab::Word(sites.horizontal[i]) == sites.xCells[i] &&
            Lab::Word(mif::cameraRoutines[i].verticalOperand) == sites.yCells[i], "healthy peer redirects retained after retirement");
    const auto handover = Ticks([] { mif::SuspendDynamicSensitivity(); });
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended, "sensitivity handover reaches suspended");
    for (unsigned i = 0; i < 5; ++i) sites.VerifyRetired(i, i == changed ? foreign : 0xB6EC18);
    if (failures) return 1;

    std::puts("path,sample,ticks,qpc_hz");
    for (unsigned i = 0; i < samples.size(); ++i) {
        std::printf("camera_unchanged,%u,%lld,%lld\n", i + 1, static_cast<long long>(samples[i]),
                    static_cast<long long>(frequency.QuadPart));
    }
    std::printf("camera_retirement,1,%lld,%lld\ncamera_handover,1,%lld,%lld\n",
                static_cast<long long>(retirement), static_cast<long long>(frequency.QuadPart),
                static_cast<long long>(handover), static_cast<long long>(frequency.QuadPart));
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    static_assert(sizeof(void*) == 4, "requires Windows x86");
    if (argc == 1) return BootstrapChild("camera_cost");
    if (argc != 4 || std::strcmp(argv[1], "--fixture-child") != 0 || std::strcmp(argv[2], "camera_cost") != 0) return 2;
    char* end = nullptr;
    const auto nonce = static_cast<std::uint64_t>(std::strtoull(argv[3], &end, 16));
    if (end == argv[3] || *end != '\0') return 2;
    return Measure(nonce);
}
