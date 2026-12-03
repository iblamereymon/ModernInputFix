# 0.3.1 continuation status

Completed the bounded implementation in CONTINUATION_0_3_1_PLAN, continuing 0.3 source/history.
DirectInput Raw acquisition, native alias authority, cooperative target publication and legacy
wheel/posting failures now have red/green behavioral evidence. Added 22 scenarios and five
mutations, recompiled genuine x86 Release/Debug and retained experimental defaults. No native
Windows/GTA qualification was substituted with host tests. Current details: FINAL_REVIEW_PT-BR.

---

# Implemented continuation plan — 0.3.0-dev

The execution plan was written before edits in CONTINUATION_PLAN. This records delivered
stages and qualification dependencies; it is not a substitute for implemented source.

1. Baseline: materialize supplied 0.2, preserve original ZIP/tag, run untouched six-suite CTest
   and original vendor/member verification. See phase3-evidence/01–13 and TEST_PLAN.
2. Proxy contracts: tests exposing COM identity/W/custom layout/native buffering/property and
   alias-lifetime errors precede fixes. `mouse_device.cpp` now keeps unsupported contracts
   native, serializes state, validates real canonical descriptors and preserves failed-operation
   state. `mouse_contract_tests` and existing notification tests exercise the actual class.
3. Physical/input state: `device_manager` owns per-hDevice state; raw slots preserve coherent
   INT64 accumulators, per-source latch cleanup and advisory active masks. Focus observer/epoch
   and foreground acquire checks prevent stale input; `raw_modules_tests` covers transitions.
4. UI: `legacy_messages` publishes HWND only and owns fields on capture. The previous cursor
   data race was reproduced with TSan and removed. `dpi_awareness` resolves/scopes APIs;
   `cursor_fix` owns observed rectangles instead of blindly unclipping globally.
5. Experiments: `raw_buffer` validates explicit x86/WOW64 wire batches; `RawInputThread` never
   duplicates the removed current message. `sensitivity_fix` validates native scalar sites,
   preserves game values and scopes multiplier operands to camera reads. Experimental defaults
   remain off; CAMERA_RESEARCH states mode factors and unresolved native behavior.
6. Config/diagnostics: schema 2 alongside 1, per-effective-feature keys, finite limits, aggregated
   module/counter/rate logging; update actual INI and documentation. No per-frame disk/parsing.
7. Verification/distribution: seven host CTest suites, fault/mutation/concurrency/sanitizer scopes,
   explicit LSan host limitation, Win32 static analysis and real clean Release/Debug cross-builds,
   PE/resource/relocation/import/export/hash checks; native smoke compiled but not executed.

Files/functions and original risks are mapped in AUDIT and ARCHITECTURE. Each stage retains
native fallback or opt-in gating; the original baseline is unchanged. No broad engine physics,
frame-rate mechanics, FOV, raw acceleration/smoothing or anticheat behavior was introduced.

Next implementation work must be driven by native failures or camera measurements. Do not
switch experimental defaults, claim stable compatibility or enable FPS/aspect fixes based only
on compilation/portable math. Native patch cleanup failure must retain valid pinned cells rather
than free referenced memory or overwrite unknown modifications.
