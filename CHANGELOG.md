# 0.11.0-dev — Feature Completion

- Raw Input: registro adiado/verificado, preservação de terceiros, geração de continuidade e stamp antes das cópias de API; ativação propaga falha real.
- Câmera: rollback incerto permanece Degraded, fronteiras/entrada são verificadas em instalação/revalidação/retirada, restauração seletiva e recuperação autônoma de handover.
- Ciclo de vida: BeginStop, clip fechado contra requisições tardias, Ready terminal sem restart, proxy com HRESULT nativo único e cópia de layouts desalinhados.
- Diagnóstico: política efetiva de sink, revogação na falha/capacidade, saturação explícita e endpoint comum de Take após release do lock.
- Validação: ASI compilado pelo hook/factory SDK, transições adversariais e benchmark before/after MSVC x86; auditoria/matriz/manual nos pacotes.
- Integração SDK: botões anônimos dos formatos padrão agora ativam Raw; confirmação distingue flags solicitadas e observadas, preservando mudanças observáveis posteriores.
- Conflito confirmado após registro invalida a reivindicação pendente antes da limpeza, preservando o registro de terceiros.
- Câmera suspende em perda terminal, inclusive sem fallback, e em falhas que retornam dispositivo nativo.
- Sem mudança de schema/dependências; perfil conservador preservado. Validação real no jogo/hardware permanece pendente.

# 0.10.0-dev — 2026-12-03

- Revalida ownership, opcode, fluxo e coeficientes dos cinco pontos de câmera antes do cache; retira somente o ponto incompatível ou numericamente inválido.
- Restaura seletivamente operandos comprovados, preservando alterações de terceiros e células residuais sob CameraDegraded. Não acrescenta hooks/endereço de câmera.
- Reutiliza certificados exatos de código/coeficientes para evitar decoder redundante, mantendo revalidação fresca em cada update após profiling nativo identificar overhead.
- Remove conversão descartada de uptime, reduz divisões em intervalos normais e trata extremos temporais sem overflow.
- Publica histograma de espera após liberar o SRW; reutiliza a observação foreground do relatório e corrige renegociação repetida com FixCursorPosition=0.
- Preserva épocas de admissão 0.9, defaults/INI schema2, ABI x86, dependências e Superpowers.
- Acrescenta laboratório Windows do ciclo da câmera e comparação reproduzível 0.8/0.9/0.10 MSVC Release x86. Limites/resultados reais em docs/REPORT_0_10_0.md.

# 0.9.0-dev — 2026-12-03

- Corrige contaminação de slots por relatórios em voo após reutilização, reset, foco e reativação, com épocas de admissão e regressões determinísticas.
- Valida o target float final por rotina, preserva saída em falhas e rejeita underflow positivo para zero.
- Valida todos os targets ativos antes de atualizar células/cache de sensibilidade. Stores separados continuam sujeitos à qualificação da sincronização com a câmera real.
- Amplia cobertura de extremos numéricos, transições suportadas, FPS/aspect e streams de até um milhão de relatórios com consumidores independentes.
- Mantém patches de câmera restritos aos cinco pontos comprovados e defaults experimentais desligados no perfil normal.
- Atualiza recursos PE para 0.9.0.0, CI e pacotes Debug/Release x86. Resultados efetivos em docs/REPORT_0_9_0.md.

# 0.8.0-dev

- Complete per-routine models for AimWeapon/legacy FollowPedWithMouse (2.5:4) and M16/sniper (3:3); keep first-person ped/rocket 3:4. Normalize Y by 0.625, 1 or 0.75 only after ordered local flow validation.
- Fix AimWeapon planning: its horizontal scalar read follows the vertical read. Nearby constants alone no longer certify a formula. Revalidate contracts immediately before transactional writes.
- Add per-routine atomic coverage states and bounded delivery trace sequences; preserve explicit pre-camera observation limits.
- Reduce common physical-device update overhead with a no-transition return and removal of redundant cache validation; avoid the final unnecessary drain-clock call.
- Always account for potential loss of a consumed malformed batch, including when performance statistics are disabled. Preserve all prior input/hook/lifecycle safeguards.
- Expand source, variable-FPS, ordered instruction and emulated x87 tests; preserve earlier suites and snapshots. New Windows x86 Release/Debug ASIs, version 0.8.0.0.
- Record temporal/projection invariants without adding speculative patches or dummy INI options. Native Windows/GTA/SA-MP/open.mp qualification remains pending.

# 0.7.0-dev — experimental partial camera/input update

- Reusable aligned Raw buffer growth (4–64 KiB on capacity error), bounded adaptive drains and control progress.
- Subscriber mask for notification fast path, cache-line separated accumulators and invalidation-safe last-device cache.
- Per-routine guarded camera transactions/cells; conditional angular normalization in first-person ped and rocket formulas.
- Shared bounded HDE operand planner; isolated site conflicts, original game references and ownership-aware native handover.
- Independent latency statistics toggle and P99.9 bucket bound when enough samples exist.
- Host queue-filter regression and windres incremental version dependency fixed.
- New normal/testing profiles, Release/Debug ASIs, source tests, five-version synthetic benchmarks and technical reports.
- No speculative frame/aspect patch: the two reconstructed mouse paths have no erroneous temporal/aspect term;
  other modes and native Windows/GTA qualification remain unresolved. See final review for acceptance gaps.

# 0.6.0-dev — Advanced Input & Sensitivity Update

- Drain at most four full buffered mouse batches per message-loop iteration,
  notifying consumers between full batches, with existing control-message progress.
- Preserve the 4096-byte aligned storage and validated x86/WOW64 decoder. Continue
  individual reads on buffered API failure; never replay a consumed malformed batch.
- Mark consumed WM_INPUT individual-read/size failures as capture faults, activating
  the existing safe native recovery or INPUTLOST path instead of empty Raw success.
- Cache SensFix source references/options and publish cells only when targets change;
  preserve menu changes, linked/independent multipliers and guarded patch ownership.
- Add opt-in cumulative latency histograms for capture, decode/publish, lock waits,
  data age, publication age, GetDeviceState and bursts. Percentiles are bucket bounds.
- Publish performance-clock frequency atomically for the new cross-thread timing use.
- Add disabled-by-default read-only camera/count tracing with checked field reads,
  fixed bounded storage and separate writer. No artificial camera correction added.
- Add behavioral burst/control/fallback/timing/reference/probe/clock tests and one
  three-version synthetic comparison using real capture source on host API doubles.
- Clean Release x86 build passed on first attempt; final regression passed 11/11 groups.
- Full angular SensFix, FPS and aspect fixes remain incomplete/blocked pending local
  instruction contracts and native GTA/SA-MP validation. No unsupported Camera flags.

---

# 0.5.0-dev — Performance & Input Precision Update

- Validate buffered packet bounds once before emission, retaining whole-batch rejection,
  x86/WOW64 layout, order and no replay on malformed suffix; bound aligned strides safely.
- Cache aggregate physical button state with per-button holder counts, preserving duplicate
  arrivals, duplicate transitions, hot removal and all 64 physical sources.
- Skip per-device latch writes on movement-only reports and latch clearing on empty frames;
  retain coherent SRW-protected X/Y and existing notification/lifecycle ownership.
- Add opt-in saturating aggregated batch/report/time/count diagnostics; no hot-path allocation
  or disk writes. Keep safe INI defaults and all earlier configuration keys.
- Add physical-state reference-model, packet-boundary, consumer-cadence and diagnostic tests;
  register the new tests in CMake and Linux CI. Preserve all previous tests.
- One synthetic comparison campaign against supplied 0.4.0 sources; results apply only to
  decoder + physical-state processing, not game FPS, physical polling or end-to-end latency.
- Buffered and SensFix remain experimental/off; no speculative frame/aspect correction.
- Clean Release Windows x86 cross-build and 10/10 final host regression groups passed;
  native Windows/GTA/SA-MP qualification remains pending.

---

# 0.4.0-dev — Stability, Performance & Critical Hotfix

- Make Raw registration idempotent; preserve foreign owners and stop unconditional 1 Hz renewal.
- Preserve known physical-device states on duplicate arrival; only removal disconnects a source.
- Yield own registration/NOLEGACY before native handover when no acquired Raw consumer remains;
  preserve active secondary/primary consumers and propagate real native acquisition errors.
- Keep NVIDIA ownership exception; positively identified late ReShade observer gets one resync.
- Gate sensitivity updates on valid acquired Raw immediate reads; harden checked patch writes,
  rollback/protection cleanup and owned-site restoration with degraded lifetime-safe cells.
- Preserve process DPI during async Auto startup, classify fallback and fix temporary DPI API
  descriptor lifetime. No scaling of relative mouse counts.
- Add targeted input diagnostics, test profile, behavioral/fault regressions and synthetic results.
- SensFix and Buffered remain experimental/off. No unproved FPS/aspect correction or game-version
  detector. Real SA-MP validation of the reported freeze is pending.

---

# ModernInputFix 0.3.1-dev — Core acquisition and UI delivery (2026-12-02)

- Reconcile Raw acquisition epochs/current foreground before cached success and setters.
- Detect capture failure in Acquire/Poll/GetDeviceState/GetDeviceData; use one native handover
  or report INPUTLOST when fallback is disabled. Preserve valid idempotent movement.
- Delegate native setters immediately so an original COM alias can change native acquisition.
- Publish the legacy target only after successful Raw acquisition; secondary native/unacquired
  configuration cannot steal the primary gameplay window.
- Preserve wheel screen coordinates, independent client-conversion failure and both indicated axes.
- Commit cursor dedup coordinates only after a successful post; retry within the existing budget.
- Aggregate legacy.post_failed; never replay failed clicks/wheel actions or use a failed down
  as double-click history.
- Add 22 actual-source boundary scenarios (21 fail on 0.3.0), five behavioral mutations and CI checks.
- Build genuine clean Windows x86 Release/Debug, verify PE32/DLL/i386/resources/imports/NX/ASLR.
- No new game address patch, version detection, dependency or enabled experiment.
- Remains development: native Windows/GTA/client/mod/hardware qualification is pending.

# ModernInputFix 0.3.0-dev — continued Core and module development (2026-11-30)

- Preserve 0.2 coherent SRW/INT64/remainder/notification protections and original v1.0.7 bytes.
- Correct ANSI tear-off/native COM identity and Unicode escape; retain native Unicode creation.
- Validate complete standard mouse formats/capabilities; use native custom/extra-button contracts.
- Remove synthesized DirectInput buffered events; positive native capacity selects native buffering.
- Serialize proxy transitions, preserve failed-operation state and foreground/focus acquisition epochs.
- Add per-physical-device absolute/button/latch ownership, DEVNOTIFY and safe removal cleanup.
- Eliminate legacy cursor metric/click races by capture-thread ownership; reproduce old race with TSan.
- Add conservative dynamic DPI Auto/window-context scope and ownership-aware cursor confinement.
- Add experimental guarded camera scalar reads/independent linked multipliers, preserving game settings.
- Reuse existing HDE32 for anchored manual camera instruction validation; validate opcode+operand at commit.
- Add experimental bounded GetRawInputBuffer native32/WOW64 decoder/queue path and safe API fallback.
- Keep sensitivity/batched capture OFF pending native/game qualification; no unproved FPS/aspect patch.
- Add schema 2, finite multiplier limits, effective toggles and aggregate module/report/API-rate diagnostics.
- Skip inactive consumer locks with an advisory bitmap; preserve SRW lifecycle authority.
- Add feature/fault/COM/multidevice/cursor/concurrency tests, native COM smoke and decoder microbenchmark.
- Actually compile clean Release and Debug Windows x86 ASIs, verify PE32/i386/DLL/NX/ASLR/resources/imports.
- No executable game-version/hash detection or associated configuration; no anticheat evasion.
- Native Windows/GTA/client/hardware matrix and stable public qualification remain pending.

# ModernInputFix 0.2.0-dev — input integrity review (2026-11-30)

- Made report snapshots and slot lifecycle coherent with a short per-consumer SRW transaction.
- Added 64-bit motion/wheel backlog and remainder-preserving LONG returns; explicit finite-limit diagnostics.
- Reset held/latch/backlog on reset and observed background input; reset absolute baseline after focus loss.
- Replaced global borrowed notification handle with isolated owned duplicates and bounded cleanup retries.
- Checked proxy event HRESULT/publication/acquired-state handling and rollback after registration failure.
- Added required foreground WM_INPUT cleanup, complete mouse packet size checks and a 256-message drain budget.
- Preserved foreground checks on QPC failure; renamed clock namespace to avoid the CRT clock() collision.
- Changed raw runner to require every regression to pass; added real-thread/fault/proxy/mutation/sanitizer coverage.
- Added native Windows input smoke/CI commands and complete master-spec feature-gap matrix.
- Built actual Windows x86 Release ASI with no compile diagnostics; native game/COM/hardware qualification remains open.

# ModernInputFix 0.1.0-dev — Windows x86 development build (2026-11-29)

- Added CMake/C++17 Windows x86 target, MinGW cross toolchain and host CTest registration.
- Corrected typed version-export lookup diagnosed by real GCC; selected windres cross preprocessor explicitly.
- Built actual optimized Release PE32 ASI with zero warnings/errors; inspected entry/imports/resources/relocations.
- Added PE rejection tests, version-export tests, build evidence and compiler-support license notices.
- Renamed development artifact/resource to ModernInputFix; original MIT and author credits retained.
- Six known raw-input acceptance defects and native/game qualification remain pending; see docs/BUILD_REPORT.md.

# ModernInputFix changelog

## Unreleased — P1 source review (2026-11-29)

- Synchronized startup, safe retries/terminal fallback, checked coordinated hooks and retained trampolines.
- Resource cleanup, CRT-aware workers, effective INI and bounded asynchronous diagnostics.
- Component/fault/concurrency/regression tests and unexecuted Windows smoke/CI.
- A06 source check passes; six original acceptance cases remain open. Native qualification pending.

## Unreleased — Phase 0 preparation (2026-11-29)

- Preserve original HighPollingRateFix 1.0.7 code, archive bytes, licenses and local snapshot reference.
- Add architecture/audit/roadmap/test/compatibility/implementation documents and EN/PT review guidance.
- Add deterministic tests of unchanged raw source, seven open acceptance reproductions and virtual rate workloads.
- Prepare nonpublishing Linux/Windows CI, Debug/Release builds, static analysis and artifact hashes.
- No production runtime behavior or original source/build files changed. No native build/hardware claims.

Original upstream history: [docs/upstream/CHANGELOG.md](docs/upstream/CHANGELOG.md).
