# 0.3 development — execution design and checkpoints

Fixed target: GTA SA 1.0 US / SA-MP. No executable-version/hash detection or version tables.
The original 0.2 ZIP and baseline/0.2.0-dev Git tag are retained. Baseline tests run before source edits.

1. Correct ANSI immediate proxy contracts. Unicode creation remains native; QI escape interfaces
   use the real COM controlling identity and transition the ANSI tear-off permanently to native.
   Buffered requests use native buffers; no reconstructed timestamps/events. Validate complete
   canonical formats; failed setters cannot commit mode/acquisition state. Cover HRESULT failures.
2. Make legacy cursor state capture-thread owned; publish only target HWND atomically. Add safe
   per-window DPI-context scope for coordinate calls, conservative Auto preserving process DPI.
   Clip ownership is explicit, checked against current rectangle, focus/size changes refresh it.
3. Device manager stores per-hDevice absolute history and held buttons; removal updates aggregate
   held state without fabricated down events. Add DEVNOTIFY, robust focus and optional latch.
4. Schema 2 configuration (schema 1 compatible), effective feature toggles, finite numeric limits,
   immutable startup publication and aggregated module/statistics diagnostics.
5. Sensitivity: verify native operands against primary code. Implement only locally validated camera
   operand changes; preserve the menu horizontal setting. No raw/menu scaling or arbitrary Y=X.
   Keep experimental code disabled until actual camera validation. FPS/aspect changes require proof.
6. Implement bounded, aligned GetRawInputBuffer decoder/drain with explicit current-message vs
   queued-message ownership, WOW64 layout and safe API fallback. Keep default individual until
   reproducible native comparative evidence. Synthetic timing is not mouse-to-photon latency.
7. TDD/fault/concurrency/mutation tests, baseline preservation, static analysis, clean real CMake
   Release Windows x86 build and PE/import/security/resource checks. Update docs and distribute.

No blanket refactor or extra runtime framework. Preserve current SRW/64-bit/count remainder and
hook/trampoline policies. Do not promise late ASI retroactively intercepts already-created devices.
Verification distinguishes portable logic, API doubles, native cross-build and unexecuted game tests.
Unavailable game/hardware measurements must remain explicitly pending; no fabricated acceptance.
