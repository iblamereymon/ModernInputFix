# Compatibility — 0.7.0-dev

The fixed target is classic GTA SA 1.0 US with SA-MP 0.3.7 / 0.3.DL / open.mp.
No native game or multiplayer execution was performed; these are targets, not certified combinations.

| Component | Policy/evidence | Remaining check |
|---|---|---|
| HighPollingRateFix | Mutually exclusive; ModernInputFix replaces its capture/proxy pipeline | Load only one |
| SilentPatch | Recognizes per-site original Y or redirected H; angular correction derives once from H | Native load order and exact local constant guards |
| External SensFix | Unknown operand pointers/entry detours refused; global H changes remain reference values | Same-address semantic rewrites cannot be fully detected; test separately |
| HighFpsFixes | No global timestep/automatic-follow patch imported | Combined camera behavior not certified |
| WidescreenFix / classic FusionFix | No render FOV or projection writes; classic sources inspected | Combined camera guards, modes and resolution changes |
| AspectRatioFixes | No HUD/TextDraw/aim-ray projection patches imported | Combined behavior untested |
| Ultimate ASI Loader, Mod Loader, CLEO, Crashes.asi, ReShade, overlays | Existing capture/proxy fallback and registration behavior retained | Actual loader/overlay/native matrix pending |

Native input fallback does not depend on camera patch success. An isolated site conflict cannot stop Raw capture.
Existing button/focus/acquisition/notification tests pass through host doubles; that is not certification of third-party binaries.
No anticheat bypass, combat mechanic modification, aim assistance or macros are included.
