# Static analysis and source review

Cppcheck 2.17.1, C++17, win32A, Windows library model, exhaustive check level,
warning/performance/portability checks, `_WIN32` + `__i386__`, own src/ and existing MinHook
header. Final command completed with exit 0 and no diagnostics across all 17 own C++ units:
phase3-evidence/86-delivery-cppcheck.log. No own-code warning suppression was added.
The model does not expand the complete Windows SDK or execute the APIs. Actual cross builds
independently compile the genuine Windows headers, with -Wall -Wextra -Wpedantic -Werror.

Initial setup logs preserve a missing Cppcheck std.cfg failure and a missing architecture macro
warning in the vendor header; the relocated tool configuration and actual x86 define corrected
those analysis-environment issues. A subsequent resourceLeak report identified dinput8 retained
only in a local variable. The process-lifetime ownership is now explicit in
HighPollingRateFix.cpp::g_dinput8Lifetime for enabled/potentially observed hooks, including
failed FreeLibrary cleanup. This is deliberate fixed retention, not a newly claimed release/unload
mechanism; existing retained-trampoline fault tests still pass. No diagnostic was silenced.

Source review covered runtime, headers, CMake/VS resources, own tests/tools, CI, original
baseline/vendor/license verification and final documentation. Current risks and evidence are
mapped in AUDIT; no static analysis result proves absence of arbitrary leaks, deadlocks, races
or memory errors. Native SensFix page/thread/cache transactions remain off and unqualified.
MSVC /analyze and Windows native sanitizers were not available/executed. LeakSanitizer failed
under this host's ptrace tracing, so leak validation remains incomplete. Host ASan/UBSan/TSan
results are separately recorded in TEST_PLAN and their exact logs.
