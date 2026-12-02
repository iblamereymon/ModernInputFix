# ModernInputFix 0.7.0 implementation plan

Goal: continue the supplied 0.6.0 source with substantive input and per-routine sensitivity improvements.
Execution: native in this session, per the authorization to implement and compile.
Stack: C++17, Win32 x86, existing MinHook/HDE32, CMake, host API doubles.

Constraints: fixed GTA SA 1.0 US, no executable version/hash detection, no global timestep patch,
no counts scaling for camera, no foreign patch overwrite, experimental camera work opt-in.

1. Preserve baseline; clone requested primary references and record commits/licenses/file findings.
2. Raw capture (`raw_input.cpp`, new `buffer_policy.h`): bounded reusable aligned buffer growth only on insufficient capacity;
   adaptive drain budget, control progress, error recovery without replay. Test native/WOW64 layouts, growth/overflow/error prefix.
3. Delivery (`device_manager.*`, `raw_input.cpp`): device hot-cache and notification subscriber mask,
   separate cache lines for consumer locks. Test cache removal/reuse, notification lifecycle and multi-consumer conservation.
4. Camera (`camera_sensitivity.h`, `sensitivity_fix.cpp`): per-routine floating-point cells, independent local transactions,
   explicit 3/4 normalization ONLY in the two source-reversed routines (first-person ped and rocket).
   Keep legacy scalar correction for the other three sites, label unknown angular behavior.
   Never generalize constants from two routines to all cameras. Preserve external all-H scalar redirection.
5. Source-derived mathematical tests: equal angular gains, arbitrary FPS packet partitions, inversion/clamps,
   FOV/zoom and requested aspects. Do not ship fictitious FrameIndependentSensitivity/AspectRatioFix toggles:
   implement additional patches only if an erroneous mouse operation is demonstrated.
   Current reversed paths already have no timestep/aspect factor; do not import automatic-follow/gamepad fixes.
6. Build/test/benchmark: preserve existing suites, add source and math tests, ASan/UBSan where available,
   compare actual source of 1.0.7/0.4/0.5/0.6/0.7 where reconstructable; record unavailable measurements explicitly.
7. Compile Release and Debug ASIs with MinGW-w64 x86; inspect PE32/imports/resources/ASLR/NX and SHA-256;
   package complete source, scripts, evidence and requested technical reports. Native Windows/GTA/hardware untested.

Review focus: isolate foreign patches by routine; stable cells on failed restore; invalid buffered tail never replays prefix;
cache invalidation on hot-unplug; timer/focus and control-message progress under backlog.
