> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

# Windows x86 Release build plan

User authorizes source review, CMake/C++17, real MSVC or MinGW-w64 x86 Release compilation,
dependency resolution, fixes to compiler errors/warnings, PE/import inspection, existing tests,
and a ZIP containing the actual ASI, updated source and build logs.

1. Restore exact current P1 source and review source/build/tests/licenses. Preserve baseline/history.
2. Provision CMake/Ninja and a genuine Windows x86 compiler/SDK; try cross compilation if MSVC absent.
3. Add CMake with explicit Win32 pointer/architecture guard, original vendored MinHook and resources;
   preserve the Visual Studio solution. Keep host tests separate from actual Windows headers/build.
4. Run real Release compile; reproduce/fix diagnostics at their cause, without warning suppression.
5. Inspect real PE32/DLL/i386, entry point, relocations, imports, resources and artifact SHA-256.
6. Run available source/regression tests and report pre-existing failures/skips accurately.
7. Package binary/INI/notices, source/history, logs/toolchain provenance and limitations.

No camera, sensitivity or new input behavior is added merely to make a build succeed. Existing
functional acceptance defects remain explicitly reported; optimized Release is a build mode,
not proof of game/anticheat compatibility. Do not claim success without a real linked binary.
