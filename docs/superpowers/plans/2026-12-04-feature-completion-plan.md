# ModernInputFix Feature Completion Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development for bounded components and executing-plans for integration. Steps use checkbox syntax.

**Goal:** Concluir a engenharia implementável da Input Engine, corrigir falhas reproduzidas e entregar evidências/artefatos nativos0.11.0-dev.

**Architecture:** Completar os owners existentes de captura, proxy, câmera e diagnóstico. Tornar explícitos ativação/continuidade/stop/rollback e manter isolamento por consumidor/rotina, sem coordenador global ou hooks especulativos.

**Tech Stack:** C++17, Win32/x86, MSVC, CMake, Python, GitHub Actions.

**Spec:** docs/superpowers/plans/2026-12-04-feature-completion-design.md

## Global Constraints
- Baseline main371d4e9184c4f2d8c7553a9d300251542466639e,0.10.0-dev; branch feature/moderninputfix-feature-completion; inventário5d4630b preservado.
- Preservar AGENTS.md,15skills,8consumidores,64fontes,ABI Win32/x86,C++17+,épocas,dependências/créditos/licenças e schema1/2.
- Lifetime process-pinned; sem hot unload, Sleep/busy-wait no hot path, hooks/offsets inventados ou gate global GTA.
- Saída0.11.0-dev/PE0.11.0.0, quatro jobs principais, PR main sem merge/release automática.
- Nenhuma hipótese vira bug sem reprodução/evidência; nenhuma qualificação sintética/nativa substitui jogo/hardware.

## Review Focus
- Registry estrangeiro muda entre query e escrita; preservar o que não é nosso e propagar incerteza.
- Reuso/reativação de slot após uma API copiar lote; nenhum byte velho pode receber época nova por emissão tardia.
- Stop e Acquire concorrentes; clip não pode reaparecer depois da revogação e Ready não pode autorizar restart terminal.
- Instrução estrangeira envolve o antigo DWORD; restauração exige geometria e rollback incompleto não fica limpo por coincidência.
- Writer falha/cap e contadores saturam; não continuar coleta dispendiosa nem publicar percentis como válidos.

## Task 1 — Captura, registro e continuidade
**Files:** Modify src/raw_input.cpp/.h, src/device_manager.cpp/.h se necessário; Create tests/unit/feature_completion_raw_tests.cpp, tools/run_feature_completion_raw_tests.py, tests/support/raw_capture_fixture.h; migrar fixtures de consumidores afetadas, preservando assertions.
**Interfaces:** Consome RawStartup::BeginStop e Open/CloseCaptureClipSession (Task3); produz `bool rawmouse::SetConsumerEnabled(int,bool)`, AcquireSlot inicialmente disabled, CaptureStopped terminal e callbacks/stamps internos de captura. Task3 consome o bool e o fixture Ready.
- [ ] RED: `startup_preserves_foreign` mantém tuple1:2/HWND77/flags concretas sem Acquire; `idle_preserves_owner` e `foreign_takeover` não removem tuple estrangeira; falhas de enumeração/apply nunca ativam receiver.
- [ ] RED: `gap_release`, `gap_unplug`, `gap_absolute_reuse` mostram ausência de held/backlog/baseline residual após lacuna; consumidor saudável contínuo preserva seus dados. `pre_data_stamp`, `pre_buffer_stamp`, `mid_buffer_reset` isolam slots modificados e entregam cada relatório uma vez ao peer inalterado.
- [ ] Implementar registro adiado, tuple própria verificada, bool de ativação, geração de continuidade observada só pelo owner físico e stamp antes de cada tentativa de API que pode obter dados. Não limpar PhysicalDevices da thread do jogo.
- [ ] GREEN: runner novo normal+ASan/UBSan; run_integrity_tests e streams090 até1000000, mutações de épocas e suites antigas pertinentes. Fixtures novas modelam Ready/registro real por fronteiras OS, sem bypass no código de produção.
- [ ] Commit componente após evidência; fornecer ao integrador contratos e migrações de testes necessárias.

## Task 2 — Patches/certificados/rollback e recuperação autônoma
**Files:** Modify src/sensitivity_fix.cpp, camera_site_lifecycle.h, patch_transaction.h, camera_operand_plan.h se necessário; tests/unit/feature_completion_camera_tests.cpp e runners; ampliar tests/integration/windows_camera_lifecycle_smoke.cpp e seu runner.
**Interfaces:** Preservar ConfigureSensitivity/UpdateSensitivity/SuspendDynamicSensitivity/CurrentCameraCoverage; estado de recuperação pertence à câmera e não depende do proxy continuar vivo. Nenhuma nova rotina/endereço.
- [ ] RED: rollbackComplete=false/residualOwned=false/protectionRestored=true não é conflito limpo; bytes parcialmente alterados não autorizam restauração de terceiro. Novo prefixo longo atravessando opcode antigo intacto não sofre escrita no operando embutido.
- [ ] RED: conflito de fluxo/coeficiente retira apenas palavras de instruções ainda comprovadas; handover com mutex temporariamente indisponível se recupera sem novo read do proxy/interface escapada. Observação/certificado inválido nunca reinstala automaticamente rotina retirada.
- [ ] Implementar prova geométrica por palavra sob coordenação, estado de incerteza persistente, limpeza certificada e manutenção autônoma bounded/process-pinned somente se pendente. Flush/proteção e possível referência própria não são o mesmo flag.
- [ ] GREEN: regressões portáteis+sanitizers e matriz0.9; casos Windows antigos+novos, inclusive retirada/recovery autônoma e proteção de edição externa. Registrar limitações reais de falha persistente de memória/OS.
- [ ] Commit componente; reportar custo/recursos e interface para testes nativos.

## Task 3 — Proxy, startup e teardown
**Files:** Modify src/raw_startup.cpp/.h, cursor_fix.cpp/.h, mouse_device.cpp; HighPollingRateFix.cpp somente hooks/ABI, coordenar bootstrap com Task4; tests/p1/raw_startup_tests.cpp, cursor_clip_tests.cpp, mouse_contract_tests.cpp e novos casos de integração.
**Interfaces:** Produz `void RawStartup::BeginStop() noexcept` com ever-Ready persistente; `void OpenCaptureClipSession() noexcept`, `void CloseCaptureClipSession() noexcept`. Consome bool SetConsumerEnabled da Task1 e helpers de diagnóstico da Task4. Raw worker chama BeginStop/Close antes da limpeza e Open antes de Ready.
- [ ] RED: stop publicado antes de liberar recursos e Start concorrente não retorna true nem reinicia após Ready; falha pre-Ready limpa permite retry só depois do worker terminar.
- [ ] RED: Acquire bloqueado entre verificação e clip não reaplica após Close; clip estrangeiro é preservado. Enable recusado por registry não retorna Raw DI_OK; fallback devolve um único HRESULT nativo e SafeFallback=0 retorna perda sem ativar slot.
- [ ] RED: LPVOID byte buffer desalinhado de16/20bytes recebe exatamente layout válido sem stores tipados incompatíveis; aliases A/W compartilhados não são envoltos com ABI suposta. Qualificar casos condicionais antes de alterar.
- [ ] Implementar stop/gate/propagação e cópia de layout segura. Preservar IUnknown e lifetime de módulos/trampolines; sem descarregar código vivo. Adicionar marcadores de formato/caps apenas se necessários à prova de participação (coordenar enum logger).
- [ ] GREEN: suites startup/proxy/clip/feature e concorrência pertinentes; native pipeline Task5 cobre API real. Commit sem editar raw_input.cpp em paralelo.

## Task 4 — Diagnósticos, precisão temporal e numérica
**Files:** Modify logger.cpp/.h, logger_windows.cpp, input_timing.h, latency_metrics.h, camera_probe.h, clock.cpp/.h; Create tools/run_feature_completion_diagnostics_tests.py e testes direcionados. Preparar patch de Take e bootstrap para integração sequencial, sem editar raw_input.cpp/HighPollingRateFix.cpp enquanto outro owner trabalha.
**Interfaces:** Produz `StartDiagnostics(const wchar_t*,const Settings&) noexcept`, preserva overload bool legacy quando necessário; `InputStatisticsEnabled()/LatencyStatisticsEnabled()/CameraSamplesEnabled() noexcept`; `inputclock::MicrosBetween(LONGLONG,LONGLONG)` sem QPC. Task1/3 convertem producer gates para helpers. Stubs de relógio migram com unidades atuais, nunca retornos artificiais para aprovar teste.
- [ ] RED: L sozinho inicia writer/emite hist sem counters de input; C exige D; all-off não cria writer; open/header/thread/cap/write failure revoga coleta e não religa após exit. Eventos normais citados não são erro; RawStopped(erro) continua erro.
- [ ] RED: perda por bin é distinta de soma saturada, zero real não é confundido com indisponível, P99.9 precisa amostras válidas; saída sinaliza transição de perda mesmo sem crescimento de count. Testar helper real em bordas, sem bilhões de iterações/setter exclusivo de teste.
- [ ] RED: Take observa um endpoint e registra todas as idades depois de liberar SRW, conservando backlog/epochs. Relógio indisponível/reverso/extremos não gera idade válida falsa. Implementar API pura e preparar integração.
- [ ] Confirmar sensibilidade com oracle literal independente: cinco ganhos, sinais/eixos/diagonal/tiny/extremos,20/30/60/75/100/120/144/165/240/360FPS, seis aspectos e transições/pausas. Corrigir apenas erro encontrado; documentar invariantes sem novo filtro/fórmula fictícia.
- [ ] GREEN: runners novos, relógio/latência/probe/logger/config anteriores e sanitizer apropriado. Um processo por bootstrap/perfil nos fixtures. Commit após integração coordenada de gates/Take.

## Task 5 — Prova nativa e infraestrutura
**Files:** Create tools/run_native_contract_probe.py, tests/integration/windows_contract_probe.cpp; native ASI pipeline smoke e runner; CMakeLists.txt/.github/workflows/ci.yml. Preservar scripts/testes históricos.
**Interfaces:** Probe reporta tuples/caps/HRESULTs sem ASI e sem testes sintéticos fingindo hardware. Pipeline usa ASI compilado/copied-hash verificado, INI isolado, janela/factory/Acquire/leitura e marcadores reais existentes. Sem novo export de teste no plugin.
- [ ] Compilar/executar probe MSVC x86 no Windows antes de inferir formato/capacidade/registro nativo. Modo manual probe-only pode evitar repetir builds aprovados; não é validação4/4 do produto.
- [ ] Exercitar ASI→hook→CreateDevice→Acquire→read, standard+extended formatos, registry estrangeiro/falha/stop e ambos perfis capture. Injeção via API Windows é sintética; se WM_INPUT real/hardware não for gerável, registrar exatamente a fronteira não coberta e manter qualificação pendente.
- [ ] Registrar runners novos no CTest host/Windows, manter source-tests/mingw/windows Debug/Release e retirar somente duplicação comprovada de runners do source-tests. Checar PE/adversarial e warnings próprios.
- [ ] Versionar CMake/version.h/INI comments/metadata para0.11.0-dev/PE0.11.0.0; sem alterar opções/defaults de engenharia ainda não qualificada.
- [ ] Executar CI afetado, corrigir causas de falha, preservar logs e estados por commit; commit infraestrutura coeso.

## Task 6 — Benchmark before/after reproduzível
**Files:** Create tools/run_feature_completion_benchmarks.py e fixtures em tests/benchmarks; reutilizar comparadores/camera lab sem alterar resultados históricos.
**Interfaces:** Consome371d4e9 e fonte final congelada, perfis imutáveis por processo, StartDiagnostics de cada fonte com mesmo boundary de arquivo/CRT controlado, QPC/SRW reais no MSVC/O2/MT x86.
- [ ] Validar fixture comum, perfis que realmente coletam quando devem, falha/timeout/CSV incompleto e conservação literal X/Y/wheel/notificações antes de aceitar medição.
- [ ] Rodadas intercaladas, warmup e101amostras nos bursts125/250/500/1000/2000/4000/8000. Acrescentar cenário concorrente nativo com1/4/8consumidores, progresso/joins limitados e diagnóstico on/off, sem claim de polling físico.
- [ ] Medir throughput/ns/CPU/percentis de bursts e custo da câmera; manter resultados adversos. Stage profiling/API/allocation somente em campanha separada quando viável, explicitando instrumentação/fronteiras e NA.
- [ ] Validar CSVs brutos/resumos/hashes, fonte/flags/VM/metodologia; associar resultados ao commit entregue, sem comparar MinGW com MSVC como ganho.
- [ ] Publicar evidências em artefatos e relatório; commit tooling/medição.

## Task 7 — Revisão, matriz e entrega
**Files:** FEATURE_COMPLETION_MATRIX.md, inventário29componentes/26chaves, AUDIT_REPORT.md, relatório de benchmark, guia SA-MP, README/CHANGELOG/BUILD_PROVENANCE.json e manifesto de pacote.
**Interfaces:** Consome evidências dos componentes/CI. Produz classificação sustentada e pacote correspondente ao código compilado.
- [ ] Revisão independente do diff final, priorizar crash/races/ownership/ABI/fallback/efeito real das opções. Corrigir P0/P1 comprovados e P2 com benefício, sem auditoria recursiva.
- [ ] Rodar suíte completa aplicável uma vez na árvore integrada, sanitizers afetados e Windows Debug/Release/MinGW; skips/blocked explícitos, não aprovados artificialmente.
- [ ] Atualizar todos os29componentes/26chaves e IDsFC com causa/solução/evidência. IMPLEMENTATION COMPLETE só após requisitos/código/integração/config/erro/fallback/testes; PRODUCTION VALIDATED depende do real. Modos/OS/hardware não testados ficam pendentes.
- [ ] Pacotes Release/Debug incluem ASI/INIs/README/CHANGELOG/LICENSE/licenças/auditoria/matriz/benchmarks/manual/proveniência/checksums; extrair e revalidar membros e ZIP. Verificar15skills/AGENTS/dependências e ausência de binários/caches no Git.
- [ ] Verificação-before-completion, commits publicados e PR main sem merge ou release. Entregar tudo concluído mesmo se fronteira física/jogo bloquear qualificação.
