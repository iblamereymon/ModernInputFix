# Camera, FPS and aspect investigation

Target is fixed GTA SA 1.0 US, used by SA-MP. These are local patch contracts, not game
version detection. Camera work remains experimental and disabled by default.

## Primary technical references checked

- [Plugin-SDK CCamera definitions](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CCamera.cpp): `m_fMouseAccelHorzntal=0xB6EC1C`, `m_fMouseAccelVertical=0xB6EC18`.
- [gta-reversed CCamera](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Camera.cpp): `CCamera::Init`, vertical baseline and initialization.
- [gta-reversed menu manager](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Frontend/MenuManager.cpp): horizontal scalar persistence/menu changes; vertical does not simply track the selected slider.
- [gta-reversed Cam](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Cam.cpp): first-person/rocket mouse paths use horizontal/vertical scalars plus different camera coefficients and FOV; gamepad paths include timestep. Some mouse camera routines remain unreversed.
- [SilentPatch source](https://github.com/CookiePLMonster/SilentPatch/blob/dev/SilentPatchSA/SilentPatchSA.cpp): ThirteenAG-attributed vertical sensitivity fix redirects five vertical operand reads to horizontal sensitivity.
- [SilentPatch changelog](https://cookieplmonster.github.io/mods/gta-sa/): independent vertical sensitivity issue and fix attribution.

References were inspected on 2026-11-30. Download hashes are recorded in phase3-evidence;
research source files are not incorporated or redistributed. Public address/operand facts are
used in an independent implementation; no external patch helper/runtime framework was added.

## What is established and what is not

The two values are separate camera scalars. The selected horizontal value and initialized
vertical value can diverge; changing raw counts globally would also change interfaces.
Existing fixes redirect these vertical reads: `0x50F048`, `0x50FB28`, `0x510C28`, `0x511E0A`,
`0x52228E`. `sensitivity_fix.cpp::BuildPlan` requires every local instruction to be FLD
`D9 05` or FMUL `D8 0D`, with expected original X/Y operand and committed executable page.
Mixed/unknown modifications are rejected for this module. Existing all-X reads are recognized
without applying another axis compensation. Manual multiplier mode additionally requires
exactly one matching horizontal read in each 64-byte preceding window, decoded on instruction boundaries from the five documented camera entries with the existing HDE32; ambiguous/invalid instruction streams fail closed. Commit revalidates both opcode and operand while captured threads are paused.

Using H for a selected Y scalar fixes scalar divergence at those reads; it does not prove
identical angular response for every camera. For example, reversed mouse camera paths retain
3-versus-4 coefficients and FOV/80 factors. FollowPedWithMouse and other contexts require
native disassembly/in-game measurement before a stronger claim. No arbitrary 0.75/1.33 raw
multiplier is introduced. Float operands retain sub-count precision; no integer input scaling
is used, so a fractional input remainder pipeline is unnecessary here.

Default neutral correction directly references the game's H scalar, preserving slider
changes. Manual independent/link modes use pinned float cells, updated at input reads; other
threads can read coherent individual floats, but no all-camera atomic X/Y snapshot is promised.
Native fallback suspends dynamic cells by restoring only owned operands. If another plugin
has changed those sites, restoration is refused and cells remain valid for process lifetime;
settings may then become stale. Log and disable this experiment rather than overwrite foreign code.

## FPS and aspect

A raw delta is displacement already accumulated across reports. Multiplying it indiscriminately
by timestep would impose a new FPS dependence. Reversed mouse and gamepad paths differ;
there is insufficient per-mode native measurement to justify a frame correction. Likewise,
FOV/zoom/projected cursor travel is not angular sensitivity. No resolution/aspect multiplier
or FPS camera patch was implemented. This is a pending empirical question, not proof that all
camera modes are frame/aspect independent or that a correction is unnecessary.

Required native qualification: fixed physical/count traces at 30/60/90/120/144/165/240/360/
unlocked FPS and all proposed aspect ratios, recording camera angles before/after for free
camera, third/first person aiming, sniper, vehicles/cinematic, each weapon/zoom, slider changes
and inversion. Repeat with neutral fix, linked/manual values and existing SensFix/SilentPatch.
Verify menu/dialog/TextDraw cursor counts are identical. No such GTA result was produced here.
