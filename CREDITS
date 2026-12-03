# Credits

HighPollingRateFix 1.0.7 — Rashid Mamarimov (sonochiwa), original design and implementation.
https://github.com/sonochiwa/sa-high-polling-rate-fix
Reference archive commit metadata: 9daf019bce179c82b39208af2da0ed8e9458e1dd.
Original MIT license and copyright remain in LICENSE without alteration.

MinHook — Tsuda Kageyu; HDE32 — Vyacheslav Patkov. Full notices in
vendor/minhook/LICENSE.txt and THIRD_PARTY_NOTICES.md.

ModernInputFix Phase 0 adds audit/design documents, deterministic source tests, baseline verification
and nonpublishing CI. It does not claim authorship of the original runtime or verified new fixes.
No release maintainer or copyright owner for future contributions is assigned by this preparation.

Current development builds add P1 startup/hooks/configuration/diagnostics, CMake build support,
portable tests and a typed Windows export lookup correction. They retain the original runtime
attribution and do not claim verified implementation of the later camera/DPI/sensitivity phases.
GCC, libstdc++, MinGW-w64 and winpthreads contributors supply statically linked compiler support;
full notices are in licenses/toolchain/ and THIRD_PARTY_NOTICES.md.

0.2.0-dev adds per-consumer input-state/lifecycle synchronization, owned notifications,
complete packet checks and foreground WM_INPUT cleanup, with regression tests and evidence.
Original HighPollingRateFix attribution, MIT license and MinHook/HDE sources remain preserved.

0.3.0-dev continues the original Core and adds native contract fallbacks, DPI/cursor/device
modules and experimental sensitivity/batch paths. The documented camera scalar issue and
five-read fix were researched using Plugin-SDK, gta-reversed, SilentPatch and ThirteenAG's
credited work; see docs/CAMERA_RESEARCH.md. No source from these reference projects is
incorporated. Existing vendored HDE32 is reused for local instruction-boundary validation.
No claim of in-game qualification or original runtime authorship is made.

## 0.6 technical references

The read-only camera diagnostic uses public field/address facts documented by
Plugin-SDK (CCamera, CCam, CTimer and CDraw). gta-reversed and SilentPatch were
consulted to distinguish camera scalars, coefficients and timing. Their source
implementations are not incorporated into this update. URLs/hashes are retained
in validation/research-sources.json. Original authors and licenses are unchanged.

## 0.7 reference research

All requested primary references and exact commits are recorded in TECHNICAL_REFERENCES.md.
New buffer policies, cache/notification changes, per-routine math and guarded planning were independently implemented.
No newly downloaded third-party source or binaries were incorporated; existing upstream/MinHook/HDE notices remain.

## 0.8.0 research

Additional PC camera disassembly/reconstruction: Almamu/gtasa-pc-matching contributors (research only, no GPL implementation imported). Local instruction/ABI facts and derived gains were independently encoded in the camera planner and tests. Exact revisions and file hashes are in validation/0.8.0/references.json. Microsoft API documentation remains the authority for Raw Input contracts. QEMU is an external optional validation tool, not part of the ASI.
