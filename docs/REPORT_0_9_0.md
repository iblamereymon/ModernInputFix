# ModernInputFix 0.9.0-dev — relatório técnico

## Base e implementação

Base oficial 0.8.0-dev em 5dd35a3, incluindo integração e AGENTS.md atualizado. Branch feature/moderninputfix-0.9.0. A atualização preserva ABI x86, C++17, MinHook/HDE, INIs schema2 e os cinco pontos de câmera. O fluxo continua Raw Input → acumuladores por consumidor → proxy DirectInput → operandos da câmera. Nenhum endereço, detour, hook de pós-câmera ou restrição de executável foi acrescentado.

| Funcionalidade | Estado 0.8.0-dev | Estado 0.9.0-dev | Evidência | Limitações |
|---|---|---|---|---|
| Camera Engine | Cinco pontos experimentais, limites de validação intermediária | Targets finais por rotina e staging de refresh antes de publicação/cache | RED/GREEN numérico, matriz de fórmulas e revisão independente | Stores H/V separados; sincronização e dispatch completos no jogo pendentes |
| SensFix X/Y | Multiplicadores independentes com LinkAxes=0, saída podia mudar em falha | Falha preserva saída, limites finais float, subnormais representáveis, underflow positivo para zero rejeitado | 14 falhas reproduzidas na base e seis casos finais aprovados | Qualificação do ambiente de ponto flutuante do jogo pendente |
| Frame independence | Invariância natural nos cinco ramos diretos | Mesmos contratos com cobertura de FPS e sequências/transições ampliada | Matriz de 8640 combinações e 200000 movimentos com mudanças de rotina/referência/FOV | Fixtures de fórmula; câmera real e movimentos automáticos exigem medição |
| Aspect sensitivity | Ganho direto independente de aspect em contexto equivalente | Seis aspectos cobertos, projeção separada de resposta angular | Matriz de fórmulas e pesquisa por fonte fixada | FOV/zoom, WidescreenFix e composição real pendentes |
| Input Latency Optimization | Fast path/cache e budgets existentes | Preserva otimizações; isolamento de lifecycle adiciona custo medido | Benchmark pareado 0.8/0.9, CPU/throughput/P50/P95/P99 de médias de bursts | Custo Win32/contenda nativa/alocações e mouse-to-photon não avaliados |
| Buffered Raw Input | Captura bounded e validação em duas passagens | Mesmo ownership com proteção de épocas e estresse ampliado | Streams até 1 milhão, x86/WOW64, foco/remoção/botões e três cadências de consumo | Filas são doubles; polling físico e agenda Windows/jogo pendentes |

## Bugs e contratos corrigidos

O produtor podia obter a máscara de consumidores, pausar e publicar um relatório em um slot liberado/reutilizado, resetado ou reativado. A reprodução determinística falhou em dez schedules antes da correção. Um teste adicional pausa antes da decodificação e rejeita uma mutação que move a admissão para depois dessa fronteira.

Cada relatório agora lê uma época global antes do processamento. ClearState avança a época do slot sob seu lock, cobrindo aquisição, liberação, reset, reativação e foco. Publicação rejeita épocas encerradas sem retirar o relatório de consumidores não modificados. O contador satura em UINT64_MAX, solicita fallback e impede wraparound. A correção usa uma leitura atomic64 por relatório, comparação por slot e CAS apenas no lifecycle. O tamanho host do acumulador continua 384 bytes. O custo MSVC/x86 precisa de medição própria.

A validação de sensibilidade antes da razão vertical rejeitava intermediários fora de float mesmo quando o target normalizado final cabia. Falhas também alteravam a saída antes de retornar false. O cálculo agora valida o resultado final e só então atribui a saída. Zero explícito é válido; subnormal representável é aceito; positivo convertido a zero é rejeitado. O refresh nativo prepara todos os targets ativos antes de publicar células e atualizar a referência armazenada. Isso fornece ausência de writes em falha de validação. Stores distintos não tornam o par X/Y atomicamente observável pelo jogo.

## Testes e evidências locais

- RED de dez schedules de lifecycle, admissão tardia e exaustão do contador, com falhas observáveis de dados/época.
- Integridade, source tests 29 casos, P1 19 invocações, funcionalidades 55 invocações e mutações de integridade aprovados.
- Address/UndefinedBehaviorSanitizer e ThreadSanitizer aprovados nos três harnesses de integridade, incluindo 40000 relatórios concorrentes para quatro consumidores.
- Câmera com 14 falhas demonstradas contra a fonte da base, seguida de seis casos aprovados, inclusive 8640 combinações e 200000 movimentos/transições. ASan/UBSan aprovado. A tolerância é quatro epsilons float relativos mais 1e-12 absoluto, cobrindo a conversão da célula e a multiplicação por coeficiente. Os limites exatos de subnormal têm testes próprios.
- Streams com 1000, 10000, 100000 e 1000000 relatórios nos caminhos accumulate, buffered x86 e buffered WOW64, três consumidores em cadências distintas, foco/remoção, movimentos e wheels exatos, botões observados e ausência de replay. ASan/UBSan aprovado. As alocações grandes ficam no fixture de teste; o buffer de produção permanece limitado a 64 KiB.
- A suíte CTest existente de 14 entradas passou com 13 aprovadas e x87_execution ignorada. As duas novas entradas 090 foram registradas e executadas pelo CTest, ambas aprovadas. As regressões 070/080 também passaram.

Os logs RED/GREEN, resultados JSON e rationale estão em validation/0.9.0/tests/. Leak detection foi desabilitado nos runs ASan locais por limitação de ptrace já conhecida. Nenhum resultado de LSan é declarado. A execução Windows continua separada desses testes de host.

### x87

O runner gera 1000 casos de instruções planejadas pela produção e tenta ELF32 Linux; ENOEXEC direciona para qemu-i386 opcional. O host desta tarefa não dispõe desse executável nem dos headers C++ multilib completos. A consulta ao cache apt encontrou configuração sem permissão de leitura. O skip local foi preservado. O CI publica o status real e o modo de execução em uma anotação x87 execution, além do JSON. Linux IA32 ou QEMU validam fragmentos x87; ABI Windows e funções completas da câmera continuam como gates distintos.

## Benchmarks comparativos

Cinco rodadas intercaladas com fixture, compilador e parâmetros idênticos, baseline extraída do commit 5dd35a3. Os 14 workloads por versão/rodada preservaram integridade. Valores completos e comandos estão em ../validation/0.9.0/benchmarks/ e ../BENCHMARKS.md. O Cloud é compartilhado e as medições têm variabilidade.

No caminho capture_accumulate, a mediana entre rodadas do custo médio mudou de 37.53–39.45 ns para 38.51–44.93 ns por relatório, dependendo do burst. Variações individuais foram de -1.59% a +13.89%. No queued_fake_win32, as variações foram de -3.48% a +8.38%. A 8000 relatórios/burst, os deltas foram aproximadamente +1.28 ns e +1.65 ns por relatório. São custos observados da execução completa, sem atribuição exclusiva a uma instrução. A correção de segurança não é apresentada como aceleração.

P50/P95/P99 descrevem médias de bursts; CPU e throughput são de host. Contenção nativa, contagem de alocações, fila do sistema, hardware, ETW e latência física ficaram não avaliados. A coerência dos pares e a conservação dos deltas são critérios de integridade, não estimativas de latência física.

## Pesquisa, compatibilidade e revisão

REFERENCES_0_9_0.md registra 15 revisões e 61 arquivos consultados com hash/licença. CAMERA_PATHS_0_9_0.md registra caminhos padrão/veículos/espectador, gates e decisões. FollowPed_SA e veículos têm fórmulas diretas H/H equilibradas, mas movimentos automáticos, clamps e transições impedem uma correção global. Espectador depende do dispatch do cliente multiplayer. A composição com ModernAim/FusionFix exige teste específico. Nenhum novo patch foi justificado nessas rotinas.

Revisão independente confirmou o isolamento de épocas, a validação final e o staging de targets. A revisão identificou proveniência histórica incompatível no helper de pacote; a proveniência 0.8 foi arquivada e a metadata atual distingue preparação de fonte e pacote real do CI. O helper exige novos binários e hashes medidos, com mensagem explícita quando faltam. A revisão final encerrou os achados de proveniência e atribuição histórica do README. Nenhum achado importante ou crítico permaneceu aberto.

## Build e distribuição

Versão do projeto/INI/strings 0.9.0-dev, recursos PE 0.9.0.0. O workflow existente mantém source-tests, mingw-release e a matriz Windows Debug/Release. As duas novas suítes participam de CTest host e dos harnesses MSVC. O pacote inclui ASI, INIs, README, CHANGELOG, licenças, PE_REPORT.json, BUILD_PROVENANCE.json e SHA256SUMS, com checksum externo do ZIP. O runner extrai o ZIP e reconfere seus membros antes do upload.

Na execução PR 47094192634, MSBuild/análise, CMake, verificação PE/adversarial e os três smokes nativos passaram em Debug e Release. O job MinGW Release passou. Os harnesses MSVC adicionais, os dois runners 090 e source-tests também passaram. Os quatro jobs concluíram com sucesso e os dois pacotes foram publicados. Nenhum resultado Windows da 0.8 é atribuído à 0.9. Os pacotes esperados são ModernInputFix-0.9.0-dev-Release-x86.zip e ModernInputFix-0.9.0-dev-Debug-x86.zip. Artefatos são disponibilizados no GitHub Actions, sem publicação de release pública. Os commits coerentes de plano, lifecycle, câmera e integração ficam na aba Commits do PR.

## Gates manuais e riscos conhecidos

MANUAL_SAMP_0_9_0.md prepara a validação do responsável. GTA SA, SA-MP 0.3.7/0.3.DL, open.mp, Windows 10/11, WidescreenFix, SilentPatch, ASI Loader, HighFpsFix, GInput, ReShade, overlays e Mod Loader permanecem sem qualificação real desta versão. Preserve os defaults experimentais desligados no perfil normal. Hot unload continua incompatível com o lifetime fixado do plugin. O objetivo desta entrega é correção demonstrada e preparação verificável para testes reais, com limites explícitos.


## Publicação e acompanhamento

PR https://github.com/iblamereymon/ModernInputFix/pull/4. O código integrado foi publicado em 4719da4. As execuções iniciadas são https://github.com/iblamereymon/ModernInputFix/actions/runs/47094192634 (PR) e https://github.com/iblamereymon/ModernInputFix/actions/runs/47094177950 (push). A conclusão dos quatro jobs e a existência dos pacotes devem ser verificadas nessas execuções. Os resultados parciais acima comprovam build/PE/smokes. A consulta final confirmou todos os quatro jobs aprovados, pacotes publicados e checksums conferidos no runner. O commit documental posterior preserva a árvore de código medida e validada nessas execuções, usando [skip ci] para evitar repetição.

As épocas protegem relatórios admitidos antes de uma transição do consumidor. Registros já enfileirados no Windows continuam classificados pelo foco observado no processamento; o RAWINPUT buffered não fornece um histórico de época de foco por registro ao plugin. Os testes de host não qualificam essa agenda física de mensagens.


## Evidência final do CI

A execução PR 47094192634 concluiu success nos quatro jobs. MSBuild/análise e CMake compilaram Debug/Release Win32. PE e nove testes adversariais passaram por configuração; CTest nativo executou os três smokes e os harnesses MSVC, inclusive câmera090 e streams090, concluíram com sucesso. O CTest host tem 16 entradas registradas e seu job passou. A execução x87 de 1000 casos passou em Linux IA32 nativo, conforme anotação do job source-tests. O skip local permanece registrado separadamente.

Os artefatos abaixo estavam publicados e não expirados. Cada um contém o ZIP de distribuição e seu checksum externo. O runner extraiu os pacotes e verificou os hashes de todos os membros. O acesso a Azure Blob no workspace é bloqueado pela rede já observada, portanto não houve download/segunda inspeção local destes ZIPs.

| Pacote | ASI SHA-256 | ZIP SHA-256 | ID do artefato |
|---|---|---|---|
| Release | 3d7d407cb81b66362a4e627bde43bd43149e3cf44a87a37092f7bd18266ae3bd | 166ca1d8ada7a3e6e8befaeb53aece7a931a58812754456a5b1b8c8bbf85c978 | 15713003078 |
| Debug | 6c7a7cd46bb7e2536686346dea3618c56dd4daf017ab6a98f68c9371481c7a88 | b209ee6510d5cafc4bb9d9429afca9d0b723daafdcc3c8cfa3d13f9429af6746 | 15712092344 |

Release https://github.com/iblamereymon/ModernInputFix/actions/runs/47094192634/artifacts/15713003078

Debug https://github.com/iblamereymon/ModernInputFix/actions/runs/47094192634/artifacts/15712092344

Os demais artefatos são baseline-Debug-Win32, baseline-Release-Win32, synthetic-results e ModernInputFix-MinGW-Release-x86-development, disponíveis na página da execução. A metadata de fonte foi atualizada com os hashes medidos, preservando a proveniência gerada dentro de cada pacote.

A versão permanece experimental para a Camera Engine. Smokes e cálculos aprovados fornecem evidência para os contratos exercitados. Qualificação de dispatch, sincronização dos leitores de câmera, modos, dispositivos físicos, mods e latência mouse-to-photon continua dependente do guia manual.

### Histórico de commits

```text
24812d2 docs: plan 0.9.0 camera and input stabilization
1097ee2 fix: isolate report admission from consumer lifecycle epochs
e34d9da fix: validate final camera targets and preserve failed refresh state
5c7a92a test: cover million-report streams and compare 0.8 versus 0.9 capture cost
2830830 build: integrate 0.9.0 tests version resources and x86 distribution
4719da4 docs: record 0.9.0 research validation benchmarks and manual qualification
4a0e653 docs: record 0.9.0 PR and verified native milestones [skip ci]
```

O commit documental final sucede esta lista e preserva a árvore de produção testada. Branch e PR ficam disponíveis para revisão e decisão de merge do responsável.
