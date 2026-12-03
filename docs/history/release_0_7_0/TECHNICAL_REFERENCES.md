# Technical references — 0.7.0-dev

All 13 requested repository groups were cloned into the development workspace and implementation files inspected.
The exact revisions and per-file SHA-256 values are in `validation/0.7.0/references.json`.
No newly downloaded source was copied into the plugin. Existing upstream/MinHook/HDE dependencies and notices are preserved.
The implementation uses documented contracts, public address/layout facts and independently written math/planning code.
For repositories with no explicit license identified, no code is incorporated or redistributed.

## gta-reversed

- Repository: [https://github.com/gta-reversed/gta-reversed](https://github.com/gta-reversed/gta-reversed)
- Commit: `7beed6d04dc4a113dcce06e096c1d432882896de`
- License review: No explicit LICENSE found in checked root; no code incorporated.
- Functions/components: CCam::Process_1rstPersonPedOnPC / Process_Rocket; CPad::UpdateMouse; CMenuManager input; CTimer::Update.
- Finding and implementation relation: Two reversed mouse branches use -3/+4 times FOV/80, without timestep; separate gamepad branches use timestep. Menu updates H; FIX_BUGS-only V=0.6H is not stock proof.
- Files: `source/game_sa/Cam.cpp`, `source/game_sa/Camera.cpp`, `source/game_sa/Pad.cpp`, `source/game_sa/MouseControllerState.h`, `source/game_sa/Timer.cpp`, `source/game_sa/MenuManager.cpp`, `source/game_sa/Frontend/MenuManager_Input.cpp`.

## plugin-sdk

- Repository: [https://github.com/DK22Pac/plugin-sdk](https://github.com/DK22Pac/plugin-sdk)
- Commit: `15f15b60bbf74c106e1b496ff92c98764abf4605`
- License review: zlib style.
- Functions/components: CCamera globals, CCam layout, CPad::UpdateMouse, CTimer globals.
- Finding and implementation relation: Confirms fixed H/V addresses, camera layout, thiscall routines and timestep addresses B7CB5C/B7CB58. Address facts are cross-checked, not a modified-game ABI guarantee.
- Files: `plugin_sa/game_sa/CCamera.cpp`, `plugin_sa/game_sa/CCam.h`, `plugin_sa/game_sa/CPad.cpp`, `plugin_sa/game_sa/CTimer.cpp`, `LICENSE`.

## SilentPatch

- Repository: [https://github.com/CookiePLMonster/SilentPatch](https://github.com/CookiePLMonster/SilentPatch)
- Commit: `74976544adc196fa664831ddc59778e684cf6af0`
- License review: MIT.
- Functions/components: Y axis sensitivity fix / horizontalSens operand redirection.
- Finding and implementation relation: Five vertical reads redirected to H. This fixes scalar divergence, not a proof of equal angular coefficients. ModernInputFix implements its own ownership-aware operand writes.
- Files: `SilentPatchSA/SilentPatchSA.cpp`, `LICENSE`.

## HighPollingRateFix

- Repository: [https://github.com/sonochiwa/sa-high-polling-rate-fix](https://github.com/sonochiwa/sa-high-polling-rate-fix)
- Commit: `9daf019bce179c82b39208af2da0ed8e9458e1dd`
- License review: MIT; existing project base retained.
- Functions/components: AccumulateMouse, RawInputThread, Take, proxy.
- Finding and implementation relation: Original v1.0.7 remains the base and one benchmark candidate. Independent consumer semantics, notifications, registration/focus behavior retained rather than replacing the current core.
- Files: `src/raw_input.cpp`, `src/mouse_device.cpp`, `LICENSE`.

## HighFpsFixes

- Repository: [https://github.com/sonochiwa/sa-high-fps-fixes](https://github.com/sonochiwa/sa-high-fps-fixes)
- Commit: `7c3d8652e8275a8dd0782b56a4108d7c40e82b1c`
- License review: MIT.
- Functions/components: FollowPedCameraRateThunk, BeginAimTimeStepGuard, UnguardedTimeStep.
- Finding and implementation relation: Automatic-follow max(1,timestep) normalization and scoped global timestep changes are not isolated mouse-count fixes. No code or temporal guard incorporated.
- Files: `src/camera/follow_camera.cpp`, `src/camera/aim_camera.cpp`, `src/game/sites/camera.h`, `src/core/timestep.cpp`, `LICENSE`.

## AspectRatioFixes

- Repository: [https://github.com/sonochiwa/sa-aspect-ratio-fixes](https://github.com/sonochiwa/sa-aspect-ratio-fixes)
- Commit: `de5d7178f0b66dc4973bd6d11f134a02dec7a2f2`
- License review: MIT.
- Functions/components: SetFovHook, CalculateAspectRatioHook, ApplyFovFix.
- Finding and implementation relation: Distinguishes requested CCam FOV, widened draw FOV and aim-ray projection. HUD and TextDraw code was not imported.
- Files: `src/world.cpp`, `src/addresses.h`, `src/geometry.cpp`, `LICENSE`.

## WidescreenFixesPack

- Repository: [https://github.com/ThirteenAG/WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack)
- Commit: `f10753bbc51b866fca36dc320ed5dd4829c56741`
- License review: GPL-3.0; no code copied.
- Functions/components: Classic GTASA.FusionFix CDraw::ConvertFOV / SetFOV, FOVManager, CMouseControllerState.
- Finding and implementation relation: Classic base FOV and render conversion are separate. Only classic GTASA module reviewed; no Definitive Edition offsets/code used. GPL source not incorporated.
- Files: `source/GTASA.FusionFix/Camera.ixx`, `source/GTASA.FusionFix/Pad.ixx`, `source/GTASA.FusionFix/Draw.ixx`, `source/GTASA.FusionFix/HighFPS.ixx`, `license`.

## SAMP-Sensfix

- Repository: [https://github.com/Montrii/SAMP-Sensfix](https://github.com/Montrii/SAMP-Sensfix)
- Commit: `1ef9bd2a46b6bc6af27c135675f97f77c1b9867e`
- License review: MIT.
- Functions/components: SetSens, detectSens, detectSpecialSens.
- Finding and implementation relation: Global/aim/scope preferences implemented by writing H and V. Useful behavior reference, not mathematical authority for camera coefficients. No Lua or bundled binaries incorporated.
- Files: `Sensfix/sensfix.lua`, `LICENSE`.

## Sensitivity-Fix-Set

- Repository: [https://github.com/Vahinkolaukausosuma/GTA-SA-Sensitivity-Fix-Set](https://github.com/Vahinkolaukausosuma/GTA-SA-Sensitivity-Fix-Set)
- Commit: `00fead3d8447465c3d43267dce35e2028a94b43a`
- License review: No explicit LICENSE found; no code incorporated.
- Functions/components: ReadInt, WriteFloat and menu flow.
- Finding and implementation relation: Confirms H/V address conventions and user expectations; external global writes alone cannot normalize per-routine coefficients. No code copied; no explicit license found.
- Files: `Gtasa_sensfix/main.cpp`.

## SDL

- Repository: [https://github.com/libsdl-org/SDL](https://github.com/libsdl-org/SDL)
- Commit: `f741721795ee8ed7ab7938dacd1483c8592ca40b`
- License review: zlib.
- Functions/components: Windows raw input pump around GetRawInputBuffer.
- Finding and implementation relation: WOW64 data offset, buffer reuse/capacity failure and batch iteration informed independent bounded geometric allocation. SDL realloc loop not copied; no SDL dependency added.
- Files: `src/video/windows/SDL_windowsevents.c`, `LICENSE.txt`.

## DirectXTK

- Repository: [https://github.com/microsoft/DirectXTK](https://github.com/microsoft/DirectXTK)
- Commit: `e6612353f64301c4f358ef8af0c39b58de40fe49`
- License review: MIT.
- Functions/components: Mouse::ProcessMessage WM_INPUT / focus transitions.
- Finding and implementation relation: Relative motion is accumulated displacement; focus state reset is separate. Architectural reference only; no dependency/code incorporated.
- Files: `Src/Mouse.cpp`, `LICENSE`.

## win32

- Repository: [https://github.com/MicrosoftDocs/win32](https://github.com/MicrosoftDocs/win32)
- Commit: `bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583`
- License review: CC-BY-4.0 documents; snippets have separate LICENSE-CODE.
- Functions/components: Standard/buffered raw input reads; QPC guidance.
- Finding and implementation relation: Removed WM_INPUT must be read with GetRawInputData before foreground default processing; drain queued packets afterwards. QPC measures software intervals, not sensor timestamps.
- Files: `desktop-src/inputdev/using-raw-input.md`, `desktop-src/inputdev/about-raw-input.md`, `desktop-src/inputdev/raw-input.md`, `desktop-src/SysInfo/acquiring-high-resolution-time-stamps.md`, `LICENSE`.

## sdk-api

- Repository: [https://github.com/MicrosoftDocs/sdk-api](https://github.com/MicrosoftDocs/sdk-api)
- Commit: `656e9656bfaef34dd29cd7ee9e1146aec17e924c`
- License review: CC-BY-4.0 documents; snippets have separate LICENSE-CODE.
- Functions/components: GetRawInputBuffer / GetRawInputData / RegisterRawInputDevices / DefRawInputProc.
- Finding and implementation relation: Buffered reads remove corresponding queued messages. WOW64 needs 8-byte alignment/size-query care. DefRawInputProc is not an extra cleanup pass (it only checks header size).
- Files: `sdk-api-src/content/winuser/nf-winuser-getrawinputbuffer.md`, `sdk-api-src/content/winuser/nf-winuser-getrawinputdata.md`, `sdk-api-src/content/winuser/nf-winuser-registerrawinputdevices.md`, `sdk-api-src/content/winuser/nf-winuser-defrawinputproc.md`, `LICENSE`.

## Primary API contracts

- [Raw Input](https://learn.microsoft.com/en-us/windows/win32/inputdev/raw-input)
- [About Raw Input](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input)
- [Using Raw Input](https://learn.microsoft.com/en-us/windows/win32/inputdev/using-raw-input)
- [GetRawInputBuffer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer)
- [GetRawInputData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputdata)
- [RegisterRawInputDevices](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices)
- [DefRawInputProc](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-defrawinputproc)
- [High-resolution timestamps](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps)

Detailed formula derivation, patch locations, guard limitations and mode coverage are in CAMERA_ENGINE.md.
The source-reversed code is not the native executable: reimplementation differences and modified-game code remain reasons
for conservative runtime checks and explicit experimental status.
