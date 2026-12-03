# Delta arquitetural 0.10.0-dev

camera_site_lifecycle.h extrai o núcleo de produção de revalidação/retirada por site, mantendo células estáticas e adaptadores reais em sensitivity_fix.cpp. PatchResult distingue conflito estrangeiro limpo de referência própria residual/falha de proteção. UpdateSensitivity revalida antes do cache e publica cobertura individual. Certificado de bytes/dependências exatas elimina HDE redundante, mas todas as leituras e ownership continuam ativos; observações incompletas não são reutilizadas. raw_input preserva épocas 0.9 e observa foreground uma vez por relatório; histogramas de espera ficam fora do lock sem mudar o instante da observação. clock separa aquisição timestamp-only da conversão de intervalo. Interfaces públicas, DirectInput e os cinco pontos permanecem. Ver REPORT_0_10_0.md; arquitetura/histórico abaixo.

> Arquitetura de câmera 0.8.0-dev e limites atuais: [CAMERA_ENGINE](../CAMERA_ENGINE.md).

# Architecture — 0.3.1-dev

## Lifetime and publication

`HighPollingRateFix.cpp::DllMain` pins the ASI and starts a CRT bootstrap worker without
waiting under loader lock. `Initialize` reads the bounded INI once, publishes immutable
`config.h::Settings`, configures sensitivity/DPI/diagnostics and installs the DirectInput
export hook. `hooks.cpp::InstallHook` retains the existing `ThreadFreezeLock` coordination,
validates MinHook results and release-publishes trampolines. Failed activation cannot reclaim
a trampoline potentially observed by another thread. Module, callbacks and successful hooks
are process-lifetime resources; hot unload is unsupported. Already-created devices remain native.

`HookedDirectInput8Create` discovers CreateDevice implementations lazily. ANSI system mice
without aggregation may get `RawMouseDevice`; Unicode creation stays native. Capture must
publish Ready before wrapping. `raw_startup.cpp::RawStartup` owns retry/wait/failure states.
No synchronous wait or patch installation was added inside DllMain.

## COM and input contracts

`mouse_device.cpp` implements an ANSI tear-off holding one transferred native reference.
Its AddRef/Release count protects the tear-off; original IUnknown is the controlling identity.
Known A interfaces are returned only after a successful native QI support probe. W/unknown
successful QI returns the original correctly typed interface and permanently hands input back
to the native device. Destruction releases our reference without unacquiring a surviving alias.
A returned native alias can also obtain other native interfaces. This intentional escape may
lose raw optimization; it prevents mismatched encodings or two competing input streams.

A per-proxy SRW serializes mode/acquisition/setters/reads. `IsStandardMouseFormat` validates
all X/Y/Z and button offsets/GUID/type/instance/flags and structure sizes. Positive
DIPROP_BUFFERSIZE, absolute axis mode, accepted custom formats/properties/action mapping,
background cooperative mode and unsupported capabilities select native input. Buffered events
are never reconstructed from frame deltas. Failed operations do not commit state prematurely.
Native buffer timestamps, sequence, overflow, partial reads and PEEK remain native contracts.
Raw immediate GetDeviceData returns NOTBUFFERED; native GetDeviceData is forwarded unchanged.

## Capture and physical sources

`raw_input.cpp::RawInputThread` owns its message-only window, registration, two maintenance
timers, WinEvent observer, device table and legacy fields. `RawWindowLease` unwinds failure
resources and restores registration only if still ours. Windows has no registration CAS;
restoration and periodic renewal remain best effort. ReShade/NVIDIA upstream policies remain.

`ReadRawInput` validates sizes/type and `ProcessRawMessage` performs foreground WM_INPUT
cleanup after reading. Individual bursts have a 256-message budget. Experimental batch mode
reads the already-removed message individually, then lets GetRawInputBuffer own only queued
records. A fixed aligned buffer and `raw_buffer.cpp::DecodeRawBuffer` validate the whole
native32/WOW64 batch before emission. An API failure disables batches; a malformed consumed
batch faults capture instead of replaying a partially delivered prefix. One timer gets explicit
progress after each raw burst. There is no polling busy loop, forced affinity or timer-resolution change.

`device_manager.cpp::PhysicalDevices` owns up to 64 hDevice records, aggregate held state and
independent absolute histories. First absolute report, geometry/domain change, removal and
focus reset establish a fresh baseline. Removing one source retains other sources' buttons.
The standard DirectInput mouse has no horizontal wheel axis; horizontal scroll is retained
internally and posted as WM_MOUSEHWHEEL, not repurposed as another DirectInput object.

## Consumer transactions and focus

Eight accumulator slots retain one short SRW transaction over lifecycle, receiving flag,
64-bit X/Y/wheels, physical-source latches and owned duplicated notification handles. The
atomic receiving bitmap is advisory: lifetime and input are rechecked under the slot lock.
`Take` drains LONG-sized values and retains the remainder. At finite INT64 saturation an
explicit diagnostic records the unavoidable limit. A slot cannot be reclaimed during a report.
Notifications are independently duplicated/signaled/replaced under the same lock.

`SetConsumerEnabled` clears acquisition epochs. Foreground is checked for every accepted
report by default. The out-of-context foreground observer handles brief leave/return excursions;
a 16 ms maintenance tick also reconciles focus/clip. `FlushFocusEpoch` clears backlog/latches,
physical held/absolute state and legacy click flags. GetDeviceState compares focus epochs and
returns INPUTLOST instead of releasing a stale frame. Reacquire begins cleanly. Immediate
state can represent only one latched press per button per read, not an arbitrary click history.

## Cursor, DPI and camera

`legacy_messages.cpp::SetTargetWindow` publishes only HWND atomically; capture owns all
metrics, double-click history and key flags. Cursor follows GetCursorPos/ScreenToClient,
not integrated raw deltas; coordinates are refreshed within the existing post budget and on
clicks. Negative screen coordinates are retained until client conversion. `dpi_awareness.cpp`
resolves modern APIs dynamically, preserves existing windows/awareness, and scopes coordinate
calls to the target window context with restoration. Relative mouse counts never receive DPI factors.

`cursor_fix.cpp` owns per-slot clip requests and a last-observed rectangle. It changes clipping
only when necessary, releases only a still-matching own rectangle and stops reclaiming after
foreign override until a focus/request transition. No Win32 API exposes true clip owner identity;
another component installing the identical rectangle cannot be distinguished.

`sensitivity_fix.cpp` is off by default. Five fixed 1.0 US camera operand sites are validated
locally; shared game sensitivity memory is never overwritten. Neutral correction redirects
vertical reads to the player's horizontal scalar. Manual multipliers use pinned atomic float
cells and refresh from the game on device reads, retaining camera/inversion/FOV logic. Patch
transactions coordinate via the existing named mutex and suspend captured process threads,
revalidate every operand and change all sites together. Native thread/page/cache failures and
camera behavior require qualification; this is not an executable identification mechanism.
See CAMERA_RESEARCH for scope and unresolved mode factors.

## Configuration, diagnostics and build

`config.cpp::ParseSettings` parses at most 64 KiB once, first duplicate wins, schema 1/2,
strict booleans and finite bounded doubles. `logger.cpp` aggregates atomic counters;
`logger_windows.cpp` owns asynchronous capped output, 1 s drain, actual module state events.
Capture never writes the log. Optional estimated rate counts delivered reports, not guaranteed
physical hardware polling or mouse-to-photon latency.

CMake builds 17 own C++ units plus unchanged MinHook/HDE32 and Windows resources as PE32
DLL with `.asi` suffix. Original VS2022 solution remains. Host test targets use separate explicit
Windows doubles; cross/native smoke targets never include them. Original source architecture
is recoverable from baseline/upstream-v1.0.7.zip, tag archive-baseline/v1.0.7 and docs/upstream;
0.2 is preserved by baseline/0.2.0-dev. See AUDIT for original function references and findings.

## 0.3.1 acquisition and delivery corrections

RawMouseDevice::ReconcileFocus/DropRawAcquisition revoke only emulated acquisition under
the existing per-proxy lock. Acquire validates epoch, current cooperative foreground and capture
before returning idempotent S_FALSE. It creates a new epoch directly after a detected excursion;
valid idempotent calls retain pending movement. Poll/GetDeviceState/GetDeviceData detect
capture failure and select existing native fallback (or INPUTLOST with fallback disabled).
The first observer of Raw focus loss returns INPUTLOST; later unacquired reads require Acquire.

Raw setters reconcile observed focus loss before their acquired-state check. Native setters
forward immediately: a returned native COM alias can Unacquire the real device without
updating our cached boolean, so that cache cannot gate native operations. Native HRESULTs
remain original. One old native-failure fixture now supplies the native acquired HRESULT
instead of requiring a proxy-side stale gate; no real check was deleted.

SetCooperativeLevel stores the emulated window after native success but does not publish it
for legacy routing. Only successful Raw Acquire publishes a non-null game HWND. A native or
not-yet-acquired secondary consumer therefore cannot redirect primary capture/UI input.
The last acquired game target remains available for legacy UI after Unacquire as before;
this does not introduce a general multiwindow emulation or a new Raw Input registration owner.

legacy_messages.cpp::PostWheels reads GetCursorPos directly in the target DPI scope. Wheel
coordinates never round-trip through clamped client coordinates; both indicated axes post once.
PostChecked aggregates failures via legacy.post_failed. TrackCursor commits the dedup position
only on success, so later eligible input retries stationary coordinates within the unchanged
500-post/s budget. Failed button/wheel messages are never replayed; failed downs do not seed
double-click history. Failure of the OS queue can still lose UI messages and is diagnosed.
No capture disk I/O, new thread, forced timer-resolution change or sensitivity/count scaling was added.
