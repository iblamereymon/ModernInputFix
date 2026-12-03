# ModernInputFix 0.10.0-dev — relatório técnico

Base: main `822db4219dfc39c76b745c80c234d8d22ef21e5d` (0.9.0-dev). Branch `feature/moderninputfix-0.10.0`. C++17, Win32/x86, MSVC prioritário, ASI. Código original MIT, dependências e avisos preservados. O plano aprovado está em [2026-12-03-010-plan.md](superpowers/plans/2026-12-03-010-plan.md).

## Implementações e correções

A atualização altera comportamento de produção, mantendo captura → publicação por consumidor → DirectInput → células da câmera. Não acrescenta endereços, detours, dependências, opções INI ou uma fórmula universal de tempo/aspect.

1. **Ownership ativo da câmera.** Cada UpdateSensitivity relê código e coeficientes e revalida ownership/opcodes antes do retorno por referência inalterada. A observação privada substitui somente operandos comprovadamente próprios pelos originais para reutilizar os validadores. Nenhuma canonicalização é escrita no código do jogo. Um certificado por ponto guarda bytes canônicos exatos e dependências de coeficientes previamente validadas; comparação byte a byte e leituras novas de todos os coeficientes permitem evitar HDE repetido. Qualquer diferença reexecuta os validadores completos. Não há hash probabilístico, cache temporal de memória nem confiança somente nos operandos. Falha de leitura, observações inconsistentes, limite de dependências excedido ou fallback ScalarOnly não geram certificado; retirada/rebuild invalidam-no.
2. **Isolamento por ponto.** Edição de terceiros ou target final inválido retira apenas a rotina afetada. Sites saudáveis continuam ativos, inclusive quando só M16 ultrapassa float final com um multiplicador Y que cabe após normalização nas outras rotinas. A retirada limpa preserva operandos estrangeiros e marca CameraConflict. Referência global inválida ainda suspende todos os pontos dependentes.
3. **Restauração seletiva conservadora.** Só escreve um operando quando endereço, valor instalado e opcode original continuam comprovados. Opcode desconhecido pode mudar o comprimento da instrução: seus bytes ficam intactos. Um endereço de célula ainda presente ou uma leitura falha mantém CameraDegraded, cobertura ativa revogada e células estáticas vivas. Falha de restauração de proteção permanece registrada conservadoramente, mesmo após uma tentativa posterior retirar os operandos. Não há reativação automática da rotina rejeitada nem promessa de hot unload.
4. **SensFix por rotina.** Preserva precisão float final, subnormais representáveis, direção, multiplicadores independentes com LinkAxes=0 e referência do jogo sem realimentação. Evolui o lifecycle: uma alteração externa nos coeficientes deixa de usar silenciosamente os targets antigos; uma falha numérica local deixa de retirar todas as rotinas. Stores X/Y continuam separados; não se declara observação atômica do par pela engine.
5. **Timestamp e duração.** MicrosSince(0,&now) adquire o timestamp e retorna zero, evitando converter uptime cujo resultado era descartado. Intervalos normais usam uma divisão, preservando truncamento; diferenças/extremos usam aritmética sem overflow com saturação. QPF/QPC indisponíveis mantêm falha explícita e saída inalterada.
6. **Telemetria fora da seção crítica.** O tempo de espera SRW continua sendo observado imediatamente após adquirir o lock; a publicação do histograma ocorre depois de liberar o lock. A mudança retira CAS de diagnóstico da transação de entrada sem deslocar a fronteira medida. Diagnóstico desligado não consulta QPC por esse mecanismo.
7. **Foreground/registro no caminho buffered e individual.** Uma observação do alvo/root por relatório substitui consultas duplicadas, sem cache entre relatórios. A comparação para renegociar Raw Input passa a incluir FixCursorPosition, igual à política real de registro. Com a opção desligada, deixa de requisitar mutex/registro a cada relatório. O registro revalida sua política dentro do próprio contrato.

## Comparação funcional e classificação

As classificações descrevem dimensões diferentes. Testes automatizados e laboratório Windows não equivalem à validação no jogo.

| Funcionalidade | 0.8.0-dev | 0.9.0-dev | 0.10.0-dev | Evidência | Limitações |
|---|---|---|---|---|---|
| Camera Engine | Cinco pontos experimentais | Targets finais e staging | Implementada experimentalmente: revalidação ativa e isolamento seletivo | Núcleo de produção testado com memória sintética; laboratório Windows no CI | Nenhum caminho novo; dispatch/ABI da função completa no GTA pendentes |
| SensFix X/Y | Normalização e multiplicadores por rotina | Contrato numérico transacional | Falha/edição isolada por rotina, sem targets obsoletos sob contrato alterado | Ownership, coeficientes, overflow seletivo e matriz 090 | Não abrange câmera padrão/veículos; pares de células não são transação atômica |
| Frame-independent sensitivity | Invariância dos cinco ramos diretos | Matriz FPS e transições | Contrato preservado e revalidado durante uso; sem compensação duplicada | Fórmulas reais modeladas e regressões 080/090 | Não certifica automação, transições ou FPS no jogo |
| Aspect ratio sensitivity | Aspect ausente do ganho direto | Seis aspectos sintéticos | Contrato preservado e rejeição de fluxo/coeficientes alterados | Validação ordenada e matriz de seis aspectos | FOV/zoom/composição WidescreenFix ainda não validados |
| Input latency | Fast paths e budgets | Épocas seguras, custo adicional medido | Timestamp-only, histograma fora do lock e observação foreground única | RED→GREEN e comparação de três fontes fixas | Nenhuma medição mouse-to-photon; custo adicional de revalidação da câmera deve ser considerado |
| Buffered Raw Input | Parsing bounded x86/WOW64 | Épocas e streams até 1 milhão | Menos trabalho por relatório e política de registro corrigida | Streams, foco/remoção/botões, concorrência e regressões anteriores | Sem parser especulativo novo, sem prova física de 8000 Hz |

Os cinco pontos continuam AimWeapon, FollowPedWithMouse legado, M16/Sniper, Ped First Person e Rocket Launcher. [CAMERA_PATHS_0_9_0.md](CAMERA_PATHS_0_9_0.md) registra o mapa herdado: FollowPed_SA direto já usa H/H com 2,5:2,5; mouse look veicular H/H com 2:2 antes de fatores compartilhados. Automação, zoom e veículos híbridos impedem extrapolar uma compensação global. Espectador depende do dispatch multiplayer/script, sem ponto único comprovado. Câmera livre, aeronaves, motos, menus e estados desconhecidos mantêm comportamento nativo onde não há contrato comprovado. Não aplicar 3/4 ou 5/8 a ramos 1:1.

## Concorrência e segurança preservadas

A leitura de época de admissão permanece no início de AccumulateMouse, antes da seleção/decodificação. ClearState avança a época sob lock; slots reutilizados/resetados/reativados rejeitam relatórios anteriores e o contador não dá wraparound. Coerência X/Y de MouseSample, saturação/recuperação de excedentes, notificações por consumidor e histórico por dispositivo permanecem intactos.

O parser buffered mantém duas passagens, alinhamento x86/WOW64, buffer limitado, budgets e sinalização de lote já consumido inválido. A mensagem WM_INPUT retirada da fila é processada individualmente antes de drenar o restante. Não se acrescentaram filas, Sleep, busy-wait, prioridade/afinidade/timer resolution global ou filtros que retenham entrada.

## Testes locais efetivamente executados

- CTest host: **17 aprovados, 1 skip (x87_execution), 0 falhas**, 18 entradas. O host não executa ELF32 e não possui QEMU; não é aprovação x87 nativa.
- Três regressões novas de entrada observadas falhando antes da mudança e passando depois: cursor-disabled sem renegociação por relatório, uma observação target/root e histograma publicado após release SRW. ASan/UBSan aprovados.
- Núcleo de lifecycle/transaction da câmera: ownership/opcode/flow/coeficientes, rollback, prepare/write/flush/protection/read failures, resíduos e overflow seletivo. Quatro programas do runner 010 aprovados, inclusive regressões 090 e transações anteriores. ASan/UBSan aprovados; somente alinhamento do decoder HDE32 preexistente é excluído do UBSan. Não é mudança da licença/vendor.
- Clock: timestamp-only, falhas QPC/QPF, precisão, extremos e saturação; UBSan e runner advanced completos aprovados.
- Streams de 1000/10000/100000/1000000 nos caminhos direto, buffered x86/WOW64, três cadências de consumo, foco e remoção aprovados. Integridade inclui 40000 relatórios com quatro consumidores e schedules determinísticos de reutilização/reativação. A repetição dos streams com ASan/UBSan e os três harnesses de integridade com ThreadSanitizer passaram após as mudanças da 0.10.

Logs e resultados selecionados em `validation/0.10.0/tests/`. Detect_leaks=0 nas execuções ASan locais; LSan não é declarado. Testes com doubles, sanitizers e x87 Linux/QEMU continuam distintos de Windows e jogo.

## Benchmarks e overhead

[run_010_benchmarks.py](../tools/run_010_benchmarks.py) fixa 0.8 em `5dd35a3faa0512925393dd3cfaec9e317e02b187`, 0.9 em `822db4219dfc39c76b745c80c234d8d22ef21e5d` e congela bytes/hashes da fonte corrente. Mesmos fixtures, compilador, flags e fronteiras nas três versões. Cinco rodadas intercaladas, três bursts de aquecimento por workload e uma execução descartada por versão; 101 amostras em cada um dos 42 workloads. Todos os resultados desfavoráveis permanecem no CSV.

No Windows Release, o runner usa MSVC /O2 /MT x86, QPC e SRW/CV reais por ABI Win32 explícita. Filas, janelas, dispositivos e notificações continuam doubles; não é uma sessão real Raw Input. CPU usa GetProcessTimes, sujeito à resolução de contabilização do SO. P50/P95/P99 são percentis de **médias de bursts**, nunca latência física por evento. Há CSVs brutos e verificação da média contra o resumo. O microbenchmark de clock separado liga clock.cpp com QPC real. O laboratório de câmera registra custo de UpdateSensitivity inalterado para explicitar o overhead da nova revalidação.

A campanha local g++ é apenas verificação/metodologia de host e não substitui MSVC. Detalhes em [BENCHMARKS.md](../BENCHMARKS.md). Alocações, cache misses, contenda/scheduling nativo, captura→consumo físico, ETW e mouse-to-photon não foram medidos. Não há percentual mínimo imposto nem alegação de ganho físico.

## Windows, distribuição e entrega

O CI existente mantém source-tests, mingw-release, windows(Debug) e windows(Release). A matriz executa MSBuild/análise, CMake Win32, verificação PE/adversarial, quatro CTests nativos, harnesses e suítes 010. O novo laboratório reserva as regiões documentadas em um filho suspenso antes do CRT, verifica ownership/PID/nonce antes de adotar as fixtures e usa VirtualAlloc/Protect/Query, ReadProcessMemory, HDE e suspensão/restauração de threads reais com fixtures x86 independentes em processos isolados. Não executa funções completas do GTA. Cobre install→update→edição→retirada seletiva→handover, incluindo referência inalterada, conflito parcial, opcode desconhecido, coeficiente, target e página inacessível.

Os pacotes são ModernInputFix-0.10.0-dev-Release-x86.zip e ModernInputFix-0.10.0-dev-Debug-x86.zip. Incluem ASI/INIs, README/CHANGELOG, LICENSE/créditos/avisos/licenças de dependências, este relatório e guia SA-MP, PE_REPORT.json, proveniência e SHA256SUMS. O CI extrai cada ZIP e reconfere todos os membros e checksum externo. O relatório empacotado registra o estado conhecido no commit; BUILD_PROVENANCE.json é produzido pelo build real. Resultados atuais e hashes definitivos serão registrados após o CI; esta preparação não declara Windows aprovado antecipadamente. PR: https://github.com/iblamereymon/ModernInputFix/pull/5.

## Revisão e riscos

Revisão independente apontou a restauração insegura sob opcode estrangeiro, corrigida e testada com política conservadora. Também foi corrigida a diferença de índices de amostra entre CSV de clock e pipeline. A revisão final não deixou achados importantes/críticos; não julgou execução MSVC, resultados de benchmark ou comportamento nos jogos sem evidência de runtime.

AGENTS.md e as 15 skills v7.0.2 permanecem byte a byte inalterados por instrução explícita. O AGENTS ainda menciona 0.9: identidade/versionamento atuais estão neste relatório/CMake/version.h, sem reescrever a orientação permanente autorizada a preservar. INIs schema2 mantêm opções e defaults; só comentários de versão mudam. Nenhum merge/release público é realizado.

[Gates manuais](MANUAL_SAMP_0_10_0.md): GTA SA, SA-MP 0.3.7/0.3.DL, open.mp, Windows 10/11 e combinações de mods não foram executados nesta tarefa. Compatibilidade é pretendida, não comprovada. Camera Engine continua experimental/desligada no perfil conservador, assim como buffered. HighPollingRateFix concorrente deve ficar fora da mesma instalação.

## Investigação de CI e bootstrap do laboratório

A primeira execução (push47145119411/PR47145226310, commit a40ffc0) aprovou source-tests, MinGW, MSVC/CMake/PE e os três smokes nativos anteriores, mas o laboratório novo falhou ao alocar regiões fixas no processo já inicializado. Não se atribui a região a heap/stack sem evidência. O bootstrap foi corrigido somente no teste: processo pai diagnostica cada região, cria filho suspenso, reserva as mesmas coordenadas documentadas antes do CRT e escreve marcadores exclusivos por região/PID/nonce. O filho só usa mapeamentos privados exatos autenticados; o pai limita espera e encerra somente o filho que criou em falha/timeout. Código/endereços de produção permanecem inalterados. A repetição nativa é necessária para validar essa correção, não uma aprovação presumida.

O helper tools/run_010_camera_comparison.py também mede o caso unchanged no mesmo laboratório contra fontes fixas0.8/0.9 e atual0.10. É uma medição descritiva (um processo por versão,20warmups/1001intervalos), separada da campanha de entrada de cinco rodadas; não se calcula significância nem ganho físico a partir dela.

## Profiling que orientou a otimização final

A execução47147321810 aprovou os quatro jobs no commit4f4d4b7, com os sete casos do laboratório Debug/Release e pacotes íntegros. O probe do pai mostrou a região de código0x500000 já reservada (erro487, AllocationBase0x450000, MEM_PRIVATE/MEM_RESERVE); constantes/referências ficaram disponíveis. Isso comprova o conflito de mapeamento, sem identificar seu proprietário como heap ou stack. A reserva pré-CRT no filho resolveu o bootstrap.

A revalidação com HDE em todas as chamadas custou mediana287,600us/P99352,400us na amostragem Release, contra aproximadamente1us nos caches históricos. Esse custo não foi escondido como ganho de desempenho. Implementou-se reutilização de certificados exatos, mantendo todas as leituras e verificações de ownership/dependências a cada atualização. O teste observa zero chamadas HDE adicionais em64repetições por ponto,320leituras completas novas e todas as16dependências por rodada dos cinco pontos. Mutações individuais das16dependências e alterações de byte invalidam a reutilização. A redução de custo nativa dessa etapa depende da nova execução do CI, não da contagem sintética de decoder.

Mensagens longas de anotações do CI foram truncadas em4096caracteres e limitadas a10por etapa. O publicador novo separa as126linhas comparativas em três etapas com nove mensagens limitadas cada, e metadata/hashes em outra etapa. A primeira campanha truncada permanece registrada como evidência parcial, sem reconstruir dados ausentes. Os CSVs completos continuam disponíveis no artefato original.
