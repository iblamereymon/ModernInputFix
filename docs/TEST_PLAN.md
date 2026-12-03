# Current 0.3.1 verification (2026-12-02)

Base tag baseline/0.3.0-dev at 7ac5b17; untouched seven-suite baseline passed before changes.
The current CTest registers eight suites, adding verify_continuation_regressions. Current
feature runner has 47 invocations: original 25 plus 22 continuation scenarios. Across raw
29, P1 19, integrity three and features 47, there are 98 scenario/program invocations, plus
ten targeted mutation checks and exact original baseline verification. Native game tests are
not counted. Current logs/results are phase4-evidence, including full CTest output (44).

continuation_tests.cpp compiles the actual proxy/capture/legacy source together with explicit
Win32/COM boundary doubles. It covers direct reacquire without an intervening read, foreground
priority, Poll/GetDeviceData capture/focus loss, native setters after alias Unacquire, inactive/
native secondary windows, failed acquire/fallback disabled, idempotent movement retention,
negative/unclamped wheel screen coordinates, both wheel flags, fine signed deltas, conversion
failure independence, stationary motion post retry, post error aggregation and double-click history.
Actual 0.3.0 runtime-source comparison: 21 red / one already green; current: 22/22 green.
The old native_failure fixture now supplies its original-device acquired HRESULT; a native
alias can change that state outside the proxy. No assertion was simply removed to get green.

Five new mutations use real altered runtime source and require a behavioral FAIL: missed focus
epoch, secondary window publication, premature cursor cache, client-clamped wheel and stale
native acquired gate. Command: python3 tools/verify_continuation_regressions.py. CI source
checks include them and the previous P1 mutations; hosted CI was not executed here.

Current ASan/UBSan and TSan scopes, real Release/Debug cross-build, PE checks and limitations
are in FINAL_BUILD_REPORT and FINAL_REVIEW_PT-BR. Native smokes were cross-compiled, not run.
The existing Windows/game qualification matrix below is still mandatory and not certified.

---

# Test plan and evidence — 0.3.0-dev

## Baseline and scopes

The exact supplied 0.2 ZIP hash is `abc214a5ca3e135f6623c7c1711bbb1e2a38738d4fee88d663c4ace932283299`.
Git tag `baseline/0.2.0-dev` preserves commit `9d8cc93d271096e21a62e7dc42b892f781ffc82e`.
A separate untouched worktree ran the previous six CTest suites successfully before source
changes (phase3-evidence/13-baseline-ctest.log). Original v1.0.7 ZIP/all 36 members, MIT and
vendor bytes remain verified by tools/verify_baseline.py. Historical red evidence is retained;
red logs are counterexamples, not failures of the final required suite.

Host test doubles are explicitly excluded from ASI/native builds. Host results prove their
asserted source contracts under these models, not Windows delivery, COM ABI or game compatibility.

## Automated commands

```sh
cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON
ctest --test-dir build/host --output-on-failure
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_tests.py --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_p1_tests.py --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_integrity_tests.py --sanitize address
python3 tools/run_integrity_tests.py --sanitize thread
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_feature_tests.py --sanitize address
python3 tools/run_feature_tests.py --sanitize thread
python3 tools/run_decoder_benchmark.py
python3 tools/verify_pe.py path/to/ModernInputFix.asi
python3 tests/tooling/test_verify_pe.py path/to/ModernInputFix.asi
```

CTest registers seven suites: the previous six plus run_feature_tests. The final suite has
29 raw-source cases, 19 P1 scenario invocations, three integrity programs, 25 feature scenario
invocations, five targeted mutation checks and exact baseline verification. Config tests contain
additional internal assertions. Counts describe invoked programs/cases, not fabricated GTA tests.

| Coverage | Actual test source / assertions |
| --- | --- |
| X/Y signs/diagonals/backlog/overflow/reset | raw_input_characterization.cpp, raw_input_concurrency_tests.cpp; 64-bit conservation and LONG remainder |
| Independent notifications/lifetime/slot reuse | raw_input_notification_tests.cpp, mouse_notification_tests.cpp; duplicate/replace/close failures, concurrent reuse |
| COM identity/A/W/native escape/lifetime | mouse_contract_tests.cpp identity, unicode, alias_lifetime; host ABI model only |
| Formats | format, format_details, caps_fallback; offsets/GUID/type/flags/count/structure/instances and extra buttons |
| Native buffered | buffered, native_flags; capacity reaches original, native PEEK and overflow HRESULT forwarded |
| Faults/transitions | failed_property/format/buffer, native_failure, acquired_format, focus_acquire/epoch, fallback_disabled, slots |
| Concurrent proxy | proxy_threads plus integrity concurrent consumers; state serialization under simultaneous reads/acquire |
| Multi-device/absolute/hot plug | modules_tests.cpp, raw_modules_tests.cpp; release/removal isolation, baseline reset, no stale latch |
| Raw batch | modules_tests.cpp native32/WOW64 malformed-suffix validation; raw_modules_tests.cpp current-message + queued reports exactly once and API fallback |
| Focus/latch | raw_modules_tests.cpp brief foreground excursion/disabled consumer/physical release; original raw regressions retained |
| DPI / cursor | dpi_scope_tests.cpp context restore/disable/failure; cursor_clip_tests.cpp ownership/focus release/foreign override; legacy_thread_tests.cpp concurrent target publication/negative origin |
| Sensitivity | sensitivity_tests.cpp scalar/link/independent/existing-fix/finite checks; native executable write/camera response NOT covered by portable math |
| Config | existing config_tests.cpp and config_v2_tests.cpp; schemas 1/2/future, finite limits, booleans, invalid settings |
| Initialization/hooks | P1 startup/hooks/bootstrap tests and three mutations; existing named mutex and trampoline lifetime retained |

## Recorded verification and limitations

Final phase3-evidence logs distinguish baseline, expected-red, corrected, sanitizer, compiler,
static analysis and PE checks. Original legacy race reproduced under TSan in 22; fixed path
passes 23 and the full feature sanitizer run. Extended stress in 44 sends 2,000,000 diagonal
reports to four concurrent consumers, asserting exact totals/every diagonal snapshot and slot
reuse. This is about one minute of synthetic contention, not a physical polling/session test.
Decoder benchmark is separately labeled in BENCHMARKS.

ASan/UBSan and TSan results are host source/model scopes. LeakSanitizer was attempted and
failed because this execution host uses tracing/ptrace; no leak-free claim follows. Static
analysis uses Cppcheck Win32 modeling; MSVC /analyze and native sanitizers remain pending.
Native startup/input/DirectInput smoke sources were cross-compiled against actual Windows
headers, not executed; prepared CI is not an executed GitHub Actions result.

## Mandatory Windows/game qualification gates

Run native smoke scripts from an x86 VS2022 developer command prompt. Then test game
startup/shutdown, deferred loader order, API failures/page guards/patch ownership, real COM
reference/encoding/custom formats/native buffering and task-switch acquisition HRESULTs.
Sensitivity must remain off until camera angle traces cover free/third/first-person/sniper,
weapons/vehicle/cinematic, menu changes, inversion, slow/fast/diagonal motion and existing mods.
Measure native GetRawInputData vs GetRawInputBuffer in WOW64, current-message ordering,
malformed/error/partial queue cases, control progress, costs and count conservation before
changing BufferedInput default.

Matrix: FPS 30/60/90/120/144/165/240/360/500/unlocked; physical 125/250/500/1000/2000/4000/8000 Hz
and bursts; DPI 400/800/1600/3200/6400; scales 100/125/150/175/200%, mixed DPI/negative monitor
coordinates; HD/FHD/QHD/4K/ultrawide and 4:3/5:4/16:9/16:10/21:9/32:9; fullscreen/windowed/
borderless; Windows 10/11; Alt+Tab/minimize/restore/dialogs/overlays/TextDraws/chat; multiple
mice/wireless/touchpads/absolute/remotes/hot plug. Prolonged hardware sessions must track
handles/memory and compare GTA original, HighPollingRateFix and ModernInputFix under the
same conditions. No such matrix result is supplied by host test success.

Acceptance for this development artifact: clean Release i386 DLL, no own compiler warnings,
all applicable host tests/mutations pass, unchanged baseline/licenses, validated hashes and
explicitly disabled unqualified experiments. Public stable acceptance additionally requires the
native/game gates; it has NOT been met.

Host runners explicitly define MIF_HOST_TESTING so native camera APIs stay excluded even
when a Windows host compiler defines _WIN32. The ASI/native smoke do not define that flag.
The source boundary regression is exercised under a simulated _WIN32 preprocessing context
in phase3-evidence/87; this verifies isolation, not MSVC execution. Final delivery checks are
83 (7/7 CTest), 84 (clean Release), 85 (Debug), 86 (Cppcheck), 88–91 (PE).
