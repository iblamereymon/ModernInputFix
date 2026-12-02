# Static analysis — 0.3.1-dev

Cppcheck 2.17.1, --check-level=exhaustive, C++17, win32A and Windows library model,
warning/performance/portability checks, _WIN32 + __i386__. All 17 own C++ units were checked
with exit 0 and no diagnostics: phase4-evidence/16-cppcheck.log. Actual Windows headers are
compiled independently by the genuine x86 cross-build with own warnings treated as errors.
No own warning suppression was added. Win32 modeling is not full SDK execution or a formal proof.

Direct review traced acquisition state through Raw/native modes, original COM aliases, failed
acquisition, cooperative-window publication, foreground epochs and cursor/wheel message posting.
22 source-boundary scenarios and five new behavioral mutations exercise these changes. The
previous original baseline/hook/integrity checks remain applicable and pass. See AUDIT for
source findings and phase4-evidence for exact scopes. The prior static report is archived in
history/STATIC_ANALYSIS_REPORT_0_3_0.md.

Native API synchronization/queued focus events, DirectInput HRESULT corner cases, process-global
Raw registration, cursor ownership and all experimental camera transactions still require native
qualification. MSVC /analyze was not available. LeakSanitizer was attempted and blocked by host
ptrace; host ASan/UBSan/TSan and synthetic conservation cannot certify native handles or game
compatibility. No absence-of-all-leaks/deadlocks/races or stable public-release claim is made.
