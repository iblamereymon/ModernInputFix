# ModernInputFix — guia de engenharia

## Identidade e baseline

ModernInputFix é um plugin ASI público, gratuito e open-source para a comunidade GTA San Andreas, SA-MP e open.mp. A versão em desenvolvimento é 0.9.0-dev, derivada da baseline 0.8.0-dev integrada em b3eb185. O alvo é Windows Win32/x86, com C++17, MSVC prioritário e CMake 3.21+. Adote padrão superior somente com suporte comprovado da toolchain e dependências. A distribuição e a autoria seguem LICENSE, CREDITS.md e THIRD_PARTY_NOTICES.md.

Comece pelo estado do Git e pelos arquivos efetivos. Preserve alterações do usuário. Use branches dedicadas, commits descritivos e Pull Requests para alterações relevantes, mantendo main como baseline estável de desenvolvimento. Merge e publicação de releases exigem autorização. O Cloud já fornece isolamento por tarefa. Use o checkout existente e crie worktrees somente quando solicitado no Cloud.

## Mapa de arquitetura e contratos

As interfaces públicas dos módulos estão nos headers correspondentes em src/. Consulte docs/ARCHITECTURE.md para contratos de lifetime/COM e CAMERA_ENGINE.md para a câmera atual. Algumas seções desses documentos e dos relatórios são históricas. docs/INTEGRATION_0_8_0.md registra a integração e a qualificação Windows posterior ao ZIP.

| Módulos em src/ | Responsabilidade e contrato |
|---|---|
| HighPollingRateFix.cpp, runtime.cpp, config.cpp | DllMain fixa o módulo e inicia worker CRT, sem esperar sob loader lock. Initialize carrega o INI limitado uma vez e publica Settings imutáveis antes dos hooks. LoadSettings e SiblingPath centralizam configuração e caminho. |
| raw_startup.cpp | RawStartup coordena Start, PublishReady, BlockRetries e estados Dormant/Starting/Ready/Failed/Fallback. Falhas transitórias permitem retry após saída do worker. Cleanup malsucedido bloqueia novas tentativas. |
| hooks.cpp, thread_freeze.cpp | InstallHook coordena MinHook e ThreadFreezeLock, publicando trampolines atomicamente. Falha de ativação retém recursos que outra thread pode ter observado. Preserve ownership e calling conventions x86. |
| mouse_device.cpp | RawMouseDevice implementa proxy ANSI DirectInput com identidade IUnknown nativa e referência transferida. Serializa aquisição, setters e leituras. Formatos/propriedades/capacidades sem cobertura selecionam entrega nativa. Unicode e interfaces desconhecidas mantêm a interface real e podem causar handover permanente. |
| raw_input.cpp, raw_input.h | Thread de captura possui janela de mensagens, registro Raw Input, timers e observadores. Start deve publicar Ready antes de envolver dispositivos. AcquireSlot/ReleaseSlot, SetConsumerEnabled, Reset e Take coordenam consumidores independentes. Take entrega MouseSample X/Y/botões coerente e conserva excedentes fora de LONG. |
| raw_buffer.cpp, buffer_policy.h | DecodeRawBuffer valida pacotes x86/WOW64 com armazenamento alinhado, reutilizável e limitado. A mensagem WM_INPUT já retirada da fila é lida individualmente antes de drenar as restantes. Preserve limites de lote/tempo e progresso de controles. Lote malformado já consumido registra perda potencial e aciona fallback, preservando prefixos válidos sem replay. |
| device_manager.cpp | PhysicalDevices mantém até 64 fontes, cache, held agregado, transições de botões e histórico absoluto por dispositivo. Hot plug, mudança de domínio e foco redefinem baselines. Remover uma fonte preserva os botões de outras fontes. |
| legacy_messages.cpp, cursor_fix.cpp, dpi_awareness.cpp | A captura possui métricas e histórico de mensagens legadas. Foco redefine épocas, backlog e latches. SetCursorRequest/ClearCursorRequest coordenam clipping por consumidor e respeitam override externo. DPI resolve APIs dinamicamente e restaura o contexto da janela. Counts relativos mantêm suas unidades. |
| sensitivity_fix.cpp, camera_sensitivity.h, camera_operand_plan.h, camera_flow_contract.h, patch_transaction.h | CalculateSensitivity/SensitivityTracker calculam alvos sem realimentar valores escalados. ConfigureSensitivity/UpdateSensitivity usam HDE32, contratos locais x87, células estáveis e transações. SuspendDynamicSensitivity restaura somente patches próprios. CurrentSensitivityState/CurrentCameraCoverage expõem estados e cobertura por rotina. |
| clock.cpp, input_timing.h, latency_metrics.h, logger.cpp, logger_windows.cpp, camera_probe.h | QPC, histogramas, contadores e trace limitado apoiam diagnóstico. Evite instrumentação onerosa com diagnóstico desligado. O trace observa entrega DirectInput. Medição de ganho pós-câmera requer o procedimento especializado. |

### Estado funcional da 0.8.0-dev

- Buffered Raw Input está implementado com orçamento de drenagem e fallback. O perfil normal usa BufferedInput=0. O perfil de teste habilita esse caminho, sujeito à qualificação no jogo.
- SensFix X/Y e Camera Engine cobrem cinco pontos com normalização por rotina, preservação da referência original e multiplicadores. Permanecem experimentais. Sensitivity.Enabled=0 no perfil normal e 1 no perfil de teste. Câmera padrão/veículos ficam fora dos cinco pontos redirecionados.
- Frame-Independent Sensitivity e Aspect Ratio Sensitivity Fix correspondem à invariância natural do caminho direto do mouse em contexto equivalente nos cinco pontos analisados. Preserve gates, zoom, FOV e movimentos automáticos. Opções INI com esses nomes estão ausentes. Consulte CAMERA_ENGINE.md antes de propor patches globais.
- Input Latency Optimization inclui cache/fast path, budgets de captura e métricas opcionais. LowLatencyMode seleciona alvo de drenagem de 250 us, com cap rígido. A opção desativada seleciona 1000 us. Ganhos físicos de latência/desempenho precisam de medição Windows/hardware.
- DPI Awareness, DirectInput Proxy, Hot Plug, Mouse Focus, Cursor Clip, Button Latch e sincronização estão implementados e têm cobertura de harnesses/smokes. A certificação dentro dos jogos e com outros mods continua pendente. Button Latch representa no máximo uma pressão por botão por leitura.
- O módulo, callbacks e hooks bem-sucedidos têm duração de processo. Preserve teardown de proxies, slots, eventos e falhas de startup. Hot unload do ASI é incompatível com o lifetime existente. O fallback nativo suspende sensibilidade até reinício.

## Diretrizes de implementação

Preserve ABI Win32, ponteiros de quatro bytes, layout, packing, registradores, pilha e convenções de chamada. Use RAII, ownership explícito e conversões verificadas. Evite comportamento indefinido, overflow, aliasing inválido e exceções atravessando fronteiras C/COM. Preserve CRT estática configurada pelo CMake e o alinhamento de 64 bytes dos acumuladores.

Priorize desempenho, estabilidade e baixa latência. Reutilize buffers e evite alocações, I/O bloqueante ou logs excessivos no caminho crítico. Mantenha curtas as transações SRW e evite bloqueios desnecessários na thread principal. Preserve coerência X/Y, revalidação de lifetime sob lock, consumidores independentes, propriedade dos eventos duplicados e publicação atômica. O bitmap de consumidores é apenas indicativo.

Preserve epochs de foco, latches, fallback e entrega nativa de eventos buffered DirectInput com timestamps/PEEK/overflow próprios. Valide contratos locais e ownership antes de patches. Restaure somente alterações ainda próprias e respeite modificações de terceiros. Preserve compatibilidade com outros ASIs sempre que tecnicamente possível. Novas restrições arbitrárias por hash/versão do executável GTA estão fora desses contratos.

Investigue regressões e prove correções com checks pertinentes. Registre falhas, skips e limites. Preserve vendor/minhook, seu HDE32, baseline/upstream-v1.0.7.zip e baseline/manifest.json. Atualizações de dependências precisam preservar créditos/licenças e ter escopo autorizado. As bibliotecas Win32 user32 e dxguid são vinculadas pelo CMake. Consulte THIRD_PARTY_NOTICES.md e licenses/ para redistribuição.

ModernInputFix.ini e ModernInputFix.testing.ini são perfis distintos. Reinicie o jogo após editar. Use docs/CONFIGURATION.md para schema, validação e defaults. Evite habilitar silenciosamente recursos experimentais no perfil público.

## Compilação e testes reproduzíveis

Execute os comandos abaixo na raiz do checkout. Windows requer Visual Studio com ferramentas C++ desktop/v143 e Python no PATH. Harnesses MSVC e smokes requerem Developer Command Prompt x86 ou VsDevCmd.bat -arch=x86 -host_arch=x64. Use diretórios de build separados para Windows, MinGW e host.

### MSVC Win32 Debug e Release

O script existente compila e instala ASI, INIs e licenças em build/windows-debug/package ou build/windows-release/package.

```powershell
powershell -File tools/build-release.ps1 -Configuration Debug
powershell -File tools/build-release.ps1 -Configuration Release
```

Para reproduzir o caminho CMake do CI, configurar uma vez e selecionar a configuração desejada nas etapas seguintes.

```powershell
cmake -S . -B build/cmake -A Win32 -DMIF_BUILD_NATIVE_TESTS=ON
cmake --build build/cmake --config Debug --verbose
cmake --build build/cmake --config Release --verbose
ctest --test-dir build/cmake -C Debug --output-on-failure --output-junit native-results.xml
ctest --test-dir build/cmake -C Release --output-on-failure --output-junit native-results.xml
```

O workflow também mantém o build MSBuild da solução com /p:Platform=Win32 e /p:RunCodeAnalysis=true, além do fixture upstream imutável. Consulte .github/workflows/ci.yml para os comandos completos e binlogs.

### MinGW e testes portáveis

Linux requer Python 3, g++, binutils para os fixtures e CMake. Cross-build requer GCC/G++ MinGW-w64 i686 e windres, com Ninja na variante do CI. O toolchain aceita MINGW_ROOT opcional apontando ao prefixo com bin/.

```sh
bash tools/build-mingw.sh Release
bash tools/build-mingw.sh Debug
cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON
ctest --test-dir build/host --output-on-failure --output-junit results.xml
```

O helper MinGW produz build/mingw-Release e build/mingw-Debug. O CI configura seu próprio build/mingw com cmake/toolchains/mingw-i686.cmake. MIF_BUILD_HOST_TESTS é incompatível com cross-compilação. As 14 suítes portáveis incluem mutações, integridade, performance, câmera 0.7/0.8 e baseline. x87_execution aceita saída 77 como skip quando o host Linux IA32/QEMU está indisponível.

### Source Tests, harnesses e smokes

Os quatro runners abaixo aceitam --compiler cl no prompt MSVC x86. Para execução portátil com g++, use python3 e omita esse argumento. Os doubles vivem em tests/support/ e MIF_HOST_TESTING seleciona suas fronteiras. Inclua corretamente esse define em novos harnesses. Reserve nomes de headers CRT para o sistema, conforme thread_crt_stub.h.

```powershell
python tools/run_tests.py --compiler cl
python tools/run_p1_tests.py --compiler cl
python tools/run_integrity_tests.py --compiler cl
python tools/run_feature_tests.py --compiler cl
python tools/run_native_startup_smoke.py
python tools/run_native_input_smoke.py
python tools/run_native_directinput_smoke.py
```

Os três últimos runners usam headers/APIs Windows reais e exigem MSVC x86. tests/unit/, tests/p1/, tests/integration/, tests/fixtures/ e tests/tooling/ contêm os testes. Os demais runners portáveis estão registrados no CMake e no job source-tests. Consulte tests/README.md e NATIVE_VALIDATION.md para detalhes.

### PE, distribuição e hashes

```powershell
python tools/verify_pe.py build/cmake/Release/ModernInputFix.asi
python tests/tooling/test_verify_pe.py build/cmake/Release/ModernInputFix.asi
cmake --install build/cmake --config Release --prefix build/package-Release
Get-FileHash build/cmake/Release/ModernInputFix.asi -Algorithm SHA256
```

Para Debug, selecione Debug na configuração e no caminho. O verificador exige DLL PE32/i386, imports, relocations, recurso de versão, ASLR e DEP/NX. O runner adversarial executa nove testes. MinGW pode ser inspecionado com os mesmos scripts e, no caminho do CI, sha256sum build/mingw/ModernInputFix.asi.

O empacotamento público reproduzível atual está na etapa Package and verify native distribution do workflow. Ela usa cmake --install, acrescenta documentação, PE_REPORT.json e BUILD_PROVENANCE.json do novo build, escreve SHA256SUMS, gera o ZIP com Compress-Archive, extrai com Expand-Archive e reconfere cada membro antes do upload. O ZIP e seu .sha256 ficam em build/dist/ no runner. Reproduza essa etapa completa quando precisar gerar um pacote local equivalente.

O script histórico python3 tools/package-release.py exige ModernInputFix.asi na raiz, debug/ModernInputFix.asi e hashes compatíveis com BUILD_PROVENANCE.json. Ele reescreve manifests e proveniência. Os ASIs foram excluídos do checkout durante a integração. Prepare e valide esses insumos antes de usar esse fluxo histórico, conforme docs/BUILDING.md. Os manifests originais do ZIP recebido e os de um novo pacote têm proveniências próprias.

## GitHub Actions e artefatos

O arquivo .github/workflows/ci.yml define três IDs de jobs. A matriz Windows os expande em quatro execuções, acionadas por push, pull_request ou workflow_dispatch, com contents read.

| Execução | Responsabilidade |
|---|---|
| source-tests | Ubuntu, CTest portátil, runners de fonte/funcionalidades, mutações e x87 com skip explícito. Publica synthetic-results. |
| windows (Debug) | Windows 2022, MSBuild/análise e CMake Win32, PE, CTest nativo, quatro harnesses cl e pacote Debug. |
| windows (Release) | Mesmo fluxo Windows para Release. |
| mingw-release | Ubuntu, cross-build i686 Release, inspeção PE/objdump e SHA-256. |

Os jobs Windows disponibilizam ModernInputFix-MSVC-Debug-x86 e ModernInputFix-MSVC-Release-x86, cada um com ZIP e checksum externo. baseline-Debug-Win32 e baseline-Release-Win32 contêm binlogs, logs, JUnit e resultados dos harnesses. MinGW publica ModernInputFix-MinGW-Release-x86-development. Os uploads de diagnóstico usam if always quando configurado, permitindo investigar falhas.

Use a interface Actions ou o CLI autenticado abaixo. Substitua RUN_ID pelo ID numérico da execução selecionada, conferindo commit, branch e evento antes de baixar.

```sh
gh run list --workflow ci.yml --limit 5
gh workflow run ci.yml --ref main
gh run view RUN_ID
gh run view RUN_ID --log-failed
gh run download RUN_ID -n ModernInputFix-MSVC-Release-x86 -D build/download-release
gh run download RUN_ID -n ModernInputFix-MSVC-Debug-x86 -D build/download-debug
```

A opção --ref do exemplo deve ser ajustada para a branch de trabalho desejada. Verifique exit codes, anotações de compilador, caso/código de saída P1, JUnit nativo e manifests. Um job verde pode conter um skip autorizado de x87. Para downloads bloqueados, registre o erro de rede e use os artefatos acessíveis na interface GitHub. Preserve TLS, checksums e proveniência. Artefatos do CI e publicação de release são operações distintas.

## Superpowers v7.0.2

Preserve integralmente as 15 skills, scripts, referências, metadados e licenças em .agents/. A proveniência fica em .agents/SUPERPOWERS.md. Descubra .agents/skills/*/SKILL.md e leia o conteúdo pertinente. Se o catálogo automático estiver ausente, abra diretamente .agents/skills/<nome>/SKILL.md. Para Codex, leia também .agents/skills/using-superpowers/references/codex-tools.md. Instruções da sessão e autorizações do usuário têm precedência. Confie nas ferramentas e modelos efetivamente disponíveis.

| Skill | Aplicação contextual |
|---|---|
| using-superpowers | Início das tarefas e seleção de skills. |
| brainstorming | Novas funcionalidades e decisões arquiteturais. |
| writing-plans | Planejamento técnico de trabalho com múltiplas etapas. |
| executing-plans | Execução inline de planos aprovados. |
| systematic-debugging | Investigar causas de bugs, falhas e regressões antes de corrigir. |
| test-driven-development | Implementar/corrigir comportamento testável com regressão demonstrada. |
| dispatching-parallel-agents | Tarefas independentes, quando as ferramentas e a sessão permitirem. |
| subagent-driven-development | Implementação modular com delegação e revisão, quando suportada. |
| requesting-code-review | Revisão de alterações relevantes. |
| receiving-code-review | Avaliar recomendações à luz do código e evidências. |
| verification-before-completion | Comprovar os resultados antes de declarar conclusão. |
| using-git-worktrees | Isolamento quando apropriado, respeitando o checkout Cloud e a autorização. |
| finishing-a-development-branch | Encerramento, commits e entrega conforme decisão já autorizada. |
| diagnosing-superpowers | Investigar problemas de seleção/execução das skills. |
| writing-skills | Criar/manter skills somente no escopo autorizado. |

## Evidência, validação e continuidade

Distinga compilação cruzada MinGW, compilação nativa Windows/MSVC, testes unitários, testes sintéticos com doubles e harnesses. Smokes nativos exercitam contratos Windows em processos isolados. Testes reais dentro de GTA SA, SA-MP e open.mp e benchmarks físicos de latência/desempenho precisam de execução e instrumentação próprias.

A execução main #35 aprovou os quatro jobs na baseline b3eb185. A integração tem evidências Windows/MSVC e smokes, mas a Camera Engine continua experimental e os testes reais nos três ambientes de jogo permanecem pendentes. Classifique estabilidade e compatibilidade somente conforme evidências suficientes. Registre falhas, skips, comandos não executados e limitações do ambiente.

Para trabalho documental, valide caminhos, referências, diff e escopo, aproveitando testes prévios ainda válidos. Para alterações funcionais, selecione e execute os checks afetados. Preserve a versão 0.9.0-dev durante esta etapa. Os próximos gates estão em NATIVE_VALIDATION.md, CAMERA_ENGINE.md, BENCHMARKS.md, TECHNICAL_REFERENCES.md e docs/FEATURE_STATUS.md. A proveniência histórica fica em BUILD_PROVENANCE.json, validation/ e docs/history/. Consulte docs/INTEGRATION_0_8_0.md para os resultados posteriores à importação.
