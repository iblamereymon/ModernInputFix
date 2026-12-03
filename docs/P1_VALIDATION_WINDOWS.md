# P1 — pending native Windows gate

Not executed here. Use VS2022/v143, Windows SDK and an x86 developer prompt from project root:

```text
python tools/verify_baseline.py
msbuild HighPollingRateFix.sln /t:Rebuild /p:Configuration=Debug /p:Platform=Win32 /p:RunCodeAnalysis=true
msbuild HighPollingRateFix.sln /t:Rebuild /p:Configuration=Release /p:Platform=Win32 /p:RunCodeAnalysis=true
python tools/run_tests.py --compiler cl
python tools/run_p1_tests.py --compiler cl
python tools/run_native_startup_smoke.py
```

Retain Debug/Release artifacts separately: the original solution shares an output path. CI uses
isolated matrix jobs. Build original baseline ZIP separately and retain logs/tool versions/hashes.
Own W4/WX remains enabled; review analysis results without blanket suppression.

The first source runners still use boundary doubles on Windows. The native smoke uses actual
SDK/SRW/CV/CRT/handles/priority and excludes tests/support; it does not load or patch GTA. It checks
bounded join, eight callers, normal priority, ready publication and terminal fallback after exit.

Then test real ASI loader ordering, early/late DirectInput, pin/thread/MinHook failures, suspended
IP validity after failed activation, overlays and startup-dialog regression cases, config disabled/
missing/invalid, nonwritable directories, exit and Application Verifier handles/heaps/loader checks.
Record exact game/client/loader/mod/OS/device versions and hashes. Existing COM, slot, focus and
buffering findings remain release blockers. No GitHub run/repository or public release was created here.
