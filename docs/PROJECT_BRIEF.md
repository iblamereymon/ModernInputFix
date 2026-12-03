# ModernInputFix — preparation scope and requirements map

Derived from the user's MASTER PROJECT specification supplied 2026-11-29. The original request
is authoritative; this map is an execution summary, not a replacement for it.

Identity: ModernInputFix, public/free/open-source community mouse input modernization for classic
GTA San Andreas, SA-MP and open.mp; x86 Win32 ASI, MIT, C++17 unless technically justified otherwise.
Base: HighPollingRateFix 1.0.7 by sonochiwa, supplied ZIP reference
`9daf019bce179c82b39208af2da0ed8e9458e1dd`.

Initial authorization: complete source audit, architecture, reference build when possible, risk
classification, module/dependency design, development/test structure, fundamental tests, acceptance
criteria, roadmap and CI. Deliver AUDIT, ARCHITECTURE, ROADMAP, TEST_PLAN, COMPATIBILITY and
IMPLEMENTATION_PLAN. Stop for approval before Core behavioral changes.

| Master phase | Planned coverage | Gate |
| --- | --- | --- |
| 0 Audit/baseline | AUDIT, architecture, exact archive/hash/tag, source tests, native CI | No invented native/game results |
| 1 Core | P1–P5: init, coherence/overflow, lifecycle/notification, buffered experiment | Original counts/capture thread; evaluate before changing default |
| 2 Sensitivity | P7–P9: actual camera/slider reads/writes, axes, FPS and aspects | Defect proven per executable/mode; no arbitrary raw compensation or dt scaling |
| 3 DPI/UI | P6: dynamic DPI capability, coordinate contexts, cursor clip | Established process mode preserved; no Windows scale on raw counts |
| 4 Input stability | P3/P4: COM, focus, buttons/latch, physical hot plug | Faithful contracts or original fallback; no phantom clicks |
| 5 Compatibility | COMPATIBILITY and P3/P6/P7 | Exact tested versions, validate bytes/regions, no blanket anticheat claim |
| 6 Architecture | ARCHITECTURE + P10 | Incremental extraction; no unnecessary framework/stubs/dependencies |
| 7 Configuration | P1/P10, CONFIGURATION design | Finite/typed/bounded values, immutable runtime snapshot, no capture parsing |
| 8 Diagnostics | P1, BENCHMARKS | Optional aggregate local logging, bounded frequency, no private input/telemetry |
| 9 Tests/benchmarks | TEST_PLAN, tests source harness and templates | Synthetic/native/hardware clearly separated |
| 10 Build/distribution | CI + P10/P11 | Original VS2022/v143/SDK/C++17/Win32 functional; W4/WX own code, notices/hash/provenance |
| 11 Public docs | EN primary, PT summary, full release translations at P10 | Only implemented/tested features documented as available; RU optional |

Cross-cutting: performance, stability, low latency, memory/thread safety, compatibility, resource
lifetime, original settings preservation, reversible/scoped behavior, no arbitrary executable changes.
No cheat/aim/fire automation or anticheat hiding. Preserve MIT copyright and vendored notices.
No new dependencies without justification. Never declare a feature complete merely because it compiles.
