# Camera engine — 0.7.0-dev

## Scope and evidence

Fixed 1.0 US. The runtime never identifies the executable by version or hash.
Only local camera instructions and operands are validated. No new inline/mid-function hook is introduced:
existing x87 memory operands are redirected to process-lifetime float cells through the existing transaction API.
The five known read operands come from the published SilentPatch 1.0 US redirection sites.
Plugin-SDK confirms H=0xB6EC1C, V=0xB6EC18. Global values are sampled, never overwritten.

| Routine | Entry | Vertical operand | 0.7 behavior |
|---|---|---|---|
| Process_1rstPersonPedOnPC | 0x50EB70 | 0x50F048 | Experimental angular normalization if local original-coefficient guard matches |
| Process_FollowPedWithMouse | 0x50F970 | 0x50FB28 | Established scalar correction and manual multipliers; angular gain unresolved |
| Process_M16_1stPerson | 0x5105C0 | 0x510C28 | Established scalar correction and manual multipliers; angular gain unresolved |
| Process_Rocket | 0x511B50 | 0x511E0A | Experimental angular normalization if local original-coefficient guard matches |
| Process_AimWeapon | 0x521500 | 0x52228E | Established scalar correction and manual multipliers; angular gain unresolved |

These are routine identities, not a claim that all first-person, free, sniper, zoom, vehicle or aiming modes share their formula.
Vehicle/automatic-follow camera paths are researched but not patched. Sniper-runabout can enter the first-person ped routine;
its variable FOV is preserved. Other sniper paths and camera transitions need native analysis.

## Derived angular correction

The two source-reversed mouse branches contain:

```
deltaYaw   = -3 * mouseX * (CCam.FOV / 80) * H
deltaPitch = +4 * mouseY * (CCam.FOV / 80) * V
```

The signs differ because of the camera convention. This comparison concerns magnitudes before clipping.
With `FixAxisImbalance=1`, H is the reference on both axes, and the vertical *camera scalar* becomes
`H * (3/4) * effectiveMultiplierY`. X becomes `H * SensitivityX`.
`effectiveMultiplierY` is SensitivityX when LinkAxes=1 and SensitivityY otherwise.
Consequently `4 * H * 3/4 = 3 * H`. The factor is applied only to the two identified routines,
not globally to raw counts or to the three unknown paths. Zoom's FOV/80 remains untouched.

When correction is off, original V is preserved unless an external H redirection already exists.
External all-H redirections are recognized per site; the source scalar is not fed back through a previous target.
Independent multipliers and LinkAxes are applied to immutable reference values.
Menu changes are sampled at acquired Raw immediate reads using one contiguous read of the two game scalars.
PreserveGameSensitivity=0 pins the initial references; it does not rewrite gta_sa.set.
No integer scaling or rounding is introduced. Float camera operands retain sub-count contributions;
there is no artificial fractional-count remainder or synthetic mouse movement.

## Local patch planning and ownership

`camera_operand_plan.h` is shared by production planning and host tests using the real vendored HDE32 decoder.
It decodes from the documented routine entry, rejects entry detours and invalid/truncated instructions,
requires the vertical site at an instruction boundary with its expected H/V source, and requires exactly one
preceding H read in the bounded local window. Each instruction is decoded from bounded scratch bytes,
so HDE read-ahead cannot overrun the input mapping.

For normalization, the local block must also reference both original magnitude-3 and magnitude-4 constants.
**This is a conservative compatibility guard, not full symbolic execution or a proof of an arbitrary modded routine.**
If that check fails, the routine remains scalar-only. If operand planning fails, the site is refused.
A same-address semantic rewrite outside the checked contract can escape detection: native qualification is still required.
Do not call these guards complete compatibility with every external SensFix.

Each site's one/two words are committed separately using the existing coordinated thread pause,
local opcode/operand revalidation, VirtualProtect, writes, instruction-cache flush, rollback and protection restoration.
A conflict on one routine does not reject unrelated routines. Unknown operand pointers are never replaced.
Existing compiler-generated game instructions preserve x87/SSE/register/flags/stack behavior; no ABI thunk is added.
Stable float cells remain allocated for process lifetime even if restoration fails.
Native handover restores owned sites; foreign changes are preserved and a degraded state is recorded.
Sensitivity then remains suspended until restart. The Raw/DirectInput core continues independently.
Float stores are individually aligned/atomic; an all-camera atomic X/Y update is not promised under arbitrary external threads.

`camera.site_active_index16_path`: high 16 bits select row index 0..4, low bits are 0=scalar-only,
1=first-person normalization, 2=rocket normalization. `camera.site_rejected` identifies the refused row.
Sensitivity states retain the existing enum; Degraded can indicate partial site availability or incomplete restoration.

## Frame independence: implemented verification, no speculative temporal patch

Raw counts are displacement. The capture accumulator is consumed once per consumer; repeated reads without new input return zero.
Both reversed mouse formulas above have no timestep multiplier; their gamepad branches have timestep and nonlinear stick terms.
For fixed FOV/scalars before natural limits, angular sum is a constant gain times total counts, independent of packet partition.
Fixtures test 25/30/60/75/90/120/144/165/240/360/500 FPS, including frames with no new reports and independent consumers.

HighFpsFixes' follow-camera clamp modifies automatic follow rates and its aim guard modifies global timestep temporarily.
Neither was copied: doing so would not prove correction of a mouse-count error and could alter gamepad/other camera behavior.
No global CTimer changes or FPS-only compensation is present. Variable FPS and real GTA camera scheduling remain native gates.
The three unreversed scalar paths and secondary camera updates are not certified frame-independent.
There is therefore **no new FrameIndependentSensitivity patch or INI option** in this release.

## Aspect and projection: no invented compensation

The two formulas use the active CCam's requested FOV, not CDraw's rendered/scaled FOV or framebuffer dimensions.
The classic FusionFix code keeps base FOV separate from converted render FOV; AspectRatioFixes also widens draw FOV separately.
A change in perceived pixels/count can therefore occur without a change in angle/count.

`horizontalFov = 2 * atan(tan(verticalFov/2) * aspect)` describes perspective conversion; it is not inserted in the input path.
Tests vary 4:3, 5:4, 16:9, 16:10, 21:9 and 32:9 with several fixed FOVs, covering projection math, not actual D3D viewports.
No unconditional aspect/4:3 multiplier is used. Actual zoom-dependent angular gain remains intentional.
There is **no new AspectRatioFix camera patch or INI option**: no erroneous aspect-dependent mouse operation was demonstrated
in these two paths. Other camera modes, external FOV modifications and aim transitions remain unresolved.

## Validation and remaining work

Formula fixtures: axis equivalence, independent multipliers, disabled correction, external scalar correction, invalid references,
330 FOV/FPS/aspect combinations. Actual host capture integration: 77 polling/frame combinations, signed diagonals,
independent consumers and no replay. Actual HDE planner fixtures reject unknown/ambiguous operands, detours,
truncated targets and scalar-looking bytes embedded in another instruction.
Patch transaction tests cover protection/write/flush/ownership/rollback faults with a memory boundary.
**These do not execute camera machine code, apply patches in GTA or prove Windows thread-suspension safety.**

Native qualification must check the local guards actually activate the intended paths, menu changes, inversion,
small diagonals, pitch limits, transitions, third-person aim, vehicles, every zoom, resolution changes and external mods.
The observational camera trace is taken at DirectInput delivery, not after camera updates; angle differences from that trace
alone must not be presented as measured per-report angular gain.
