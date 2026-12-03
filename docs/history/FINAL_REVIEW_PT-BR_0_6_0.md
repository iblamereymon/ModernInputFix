# ModernInputFix 0.6.0-dev — relatório técnico final

## Resultado

**Entrega parcial.** Há implementação nova em captura, recuperação de falhas,
SensFix por referência e instrumentação. As cinco funcionalidades não foram
finalizadas como correções estáveis. Sem Windows nativo, GTA e SA-MP, não há prova
de igualdade angular, de estabilidade real ou de redução de input lag.

| Funcionalidade | Implementação | Testes | Validação nativa | Pendências |
| --- | --- | --- | --- | --- |
| Buffered Raw Input | Implementada experimentalmente: drenagem limitada de lotes completos, notificação entre lotes e recuperação explícita de falha individual | Ordem/counts, 700 relatórios, botões, scroll vertical/horizontal, x86/WOW64 e controle/falhas aprovados no host | Não executada | Mouses físicos, WOW64 real, CPU/driver e erros do Windows |
| SensFix X/Y | Parcialmente implementada: escalares, multiplicadores e patches existentes preservados; nova atualização por referência sem reaplicar alvos estáveis | LinkAxes, menu, multiplicadores, fontes inválidas, reconhecimento de correção e transações de patches aprovados | Não executada | Correção dos coeficientes por câmera e prova de proporção angular |
| Input Latency Optimization | Parcialmente implementada: drenagem antecipada limitada e instrumentação real opcional na pipeline | Idade/publicação, histogramas, saturação e relógio concorrente aprovados; campanha sintética concluída | Não executada | Medir latência nativa, GetDeviceState real, contenção e CPU idle/atividade |
| Frame-Independent Sensitivity | Bloqueada por limitação técnica/ambiental; nenhuma compensação de FPS instalada; trace angular fornecido | Conservação de counts anterior preservada; diagnóstico testado com memória simulada | Não executada | Identificar operação defeituosa no binário/câmera e validar ângulos por FPS |
| Aspect Ratio Sensitivity Fix | Bloqueada por limitação técnica/ambiental; nenhuma compensação de resolução instalada; trace fornece FOV/aspect/ângulos | Decodificação e rejeição de snapshots inválidos testadas | Não executada | Demonstrar diferença angular real, distinguindo projeção/FOV e mods de widescreen |

Nenhuma funcionalidade foi classificada como desnecessária: a ausência de uma
causa confirmada não demonstra a ausência do problema. Buffered, SensFix e probe
continuam experimentais. Não foram adicionadas flags Camera sem implementação.

## Controle de execução e preservação

Base exata: ZIP 0.5.0-dev da entrega anterior, SHA-256
`342785c2c2ea9ff740b4fe222887fc01546104dc57f45059a6b9c919c853b19f`.
O ambiente temporário anterior não estava presente; a mesma versão foi recuperada
pelo identificador da entrega, sem reiniciar o projeto ou substituir a baseline.

Execução direta, sem subagentes, revisores recursivos, checkpoints ou ZIPs intermediários.
Uma campanha comparativa, uma rodada final completa e uma tentativa de build Release.
O código foi congelado antes da regressão/build; os hashes permaneceram idênticos.
Nenhuma implementação foi reaberta após o congelamento.

Registro idempotente, chegadas duplicadas, estados físicos, aquisição DirectInput,
fallback nativo, DPI e ownership dos patches foram preservados. Nenhum log novo
0.5/0.4 ou teste no computador que apresentou o problema 0.3.1 foi fornecido.
Não se declarou resolvido naquele computador o travamento histórico da câmera/mira.

## Causas e mudanças concretas

| Achado | Alteração | Limite |
| --- | --- | --- |
| Só um lote de 4096 bytes era drenado antes de voltar a GetMessage, mesmo com backlog | Até quatro lotes completos consecutivos; notificação após cada completo; saída imediata em parcial/vazio/erro | Limite de trabalho preserva atendimento do controle; sem espera para acumular |
| Falha da leitura do WM_INPUT atual apenas registrava erro e podia deixar uma leitura Raw vazia ser tratada como normal | Erro de GetRawInputData, truncamento ou tamanho inválido marca CaptureStopped; proxy usa fallback existente ou INPUTLOST | Não recupera retroativamente dados que o sistema não devolveu; não sintetiza/reproduz movimentos |
| Alvos manuais SensFix eram recalculados/publicados em toda leitura válida mesmo sem mudança do menu | SensitivityTracker guarda fontes/opções; UpdateSensitivity só publica células quando mudam | Leitura das fontes do menu permanece; não é a correção de coeficientes angulares |
| Frequência do relógio antes era lida apenas no contexto de captura; a nova instrumentação também a lê no consumidor | Frequência publicada por atômico; leitura/recuperação concorrente testada | Não altera QPC, timers globais ou prioridade |
| Faltavam pontos de observação para separar idade da entrada de câmera/FOV | Histogramas e trace de câmera/counts opcionais, sem escrita de memória do jogo | Diagnóstico com overhead e validação nativa pendente |

O buffer continua **4096 bytes, alinhamento 8**. Cabem usualmente 102 pacotes x86
ou 85 WOW64. Não foi necessário aumentar memória: o teste de backlog mostrou que
reutilizar o buffer com limite resolve a drenagem sem alocar por relatório.
A emissão só começa após validar todo o lote; layouts/ordem do decodificador
0.5 foram preservados. O WM_INPUT retirado por GetMessage é sempre lido via
GetRawInputData, separadamente dos registros ainda enfileirados.

Erro da API buffered desativa esse caminho e deixa os registros ainda enfileirados
para leitura individual. Um prefixo válido de lotes anteriores permanece publicado,
sem replay. Lote consumido inválido marca falha da captura e não emite prefixo.
Falha da leitura individual do evento já retirado solicita recuperação nativa.
Essas situações são distintas nos testes. O caminho não retorna sucesso de Raw
para esconder uma falha individual confirmada.

GetRawInputBuffer consome o lote que devolve; não foram criados novos HRAWINPUTs
nem chamadas duplicadas de DefWindowProc sobre esses registros. O cleanup do
WM_INPUT individual foreground permanece após sua leitura. Não se adicionou
DefRawInputProc sobre eventos já tratados. Contratos Microsoft consultados:
[GetRawInputBuffer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer),
[Raw Input Overview](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input).

## SensFix e investigação da câmera

Plugin-SDK confirma os escalares 0xB6EC1C/0xB6EC18. A fonte gta-reversed apresenta
coeficientes X=3/Y=4 e fator FOV/80 em caminhos de primeira pessoa/rocket, sem
multiplicação do mouse por timestep nesses trechos; o ramo de gamepad é diferente.
Vários modos importantes ainda aparecem não revertidos. Isso **não** confirma o
contrato de instruções do binário/mods carregados. A fonte SilentPatch consultada
redireciona cinco leituras verticais para o escalar horizontal; essa alteração
não é, sozinha, prova de igualdade angular em todos os modos.

Assim, não se aplicou um 0,75 global nem se alteraram constantes de câmera sem
validação dos pontos responsáveis. As proteções locais existentes validam
opcode/operando e reconhecem certos conjuntos de leituras já redirecionadas.
O estado 3 significa AlreadyCorrected para esse contrato; não identifica qual
mod fez a alteração. Patches desconhecidos permanecem motivo de recusa do módulo.

A nova atualização manual calcula sempre a partir das fontes originais, não dos
alvos já multiplicados. O teste mantém fontes estáveis por 10000 atualizações,
altera o menu e as opções e confirma ausência de multiplicação cumulativa.
Não há escala/fracionamento de counts inteiros na camada Raw; os alvos de câmera
continuam floats, portanto não foi introduzido um pipeline de resíduos artificiais.

| Opção | Interação efetiva |
| --- | --- |
| Enabled=0 | Não aplica o módulo SensFix |
| FixAxisImbalance=1 | Usa X como referência de Y nos sites suportados; não comprova proporção angular |
| SensitivityX=1.0 | Multiplicador neutro sobre a referência X |
| SensitivityY=1.0 | Multiplicador neutro sobre a referência Y selecionada |
| LinkAxes=1 | O multiplicador X também é usado em Y; SensitivityY é ignorado |
| LinkAxes=0 | Aplica multiplicadores independentes |
| PreserveGameSensitivity=1 | Acompanha fontes lidas do jogo/menu |
| PreserveGameSensitivity=0 | Usa referências capturadas na ativação; não multiplica alvos anteriores |

Correção preexistente reconhecida pode manter Y referenciado a X mesmo com
FixAxisImbalance=0; o plugin não tenta desfazer patch de terceiros. Atualizações
manuais, ownership, rollback e restauração continuam isolados do Core.
Inversão vertical e zoom não foram modificados; seu comportamento real ainda exige teste.

## FPS e aspect ratio

Não foi identificada/validada no binário uma operação específica que autorize
compensar FPS. CTimer/timestep, física e câmeras não foram alterados. Counts são
deslocamentos acumulados: não foram multiplicados indiscriminadamente por delta time.
A conservação na pipeline é distinta da rotação do GTA, e não certifica os modos
livre, mira terceira/primeira pessoa, sniper, zoom ou veículos.

Também não se demonstrou defeito angular causado pelo aspect. Não há fator por
largura/altura, mudança de FOV ou opção fictícia. Projeção, FOV/zoom e sensação
visual devem ser separados da rotação real. HighFpsFixes, SilentPatch, WidescreenFix
e AspectRatioFixes ainda precisam de testes combinados no GTA.

O probe novo avança a validação: lê dados observacionais, sem alterar a câmera,
para relacionar counts efetivamente entregues com campos angulares e contexto.
Suas leituras podem atravessar uma atualização do jogo; são diagnóstico experimental,
não uma medição sincronizada no fim de cada frame.

## Instrumentação de latência e thread

Ativação: Debug.Enabled=1 e LogInputStatistics=1. Estatísticas desligadas por padrão.
Sem essa opção, os escopos não chamam QPC. Não há alocação ou disco no caminho de
entrada; histogramas fixos de atômicos são gravados pelo writer existente.

| Métrica | Pontos de medição |
| --- | --- |
| capture_processing | Entrada/saída de AccumulateMouse, incluindo validação de foco, acumuladores e legado |
| buffered_decode_and_publish | Chamada do decodificador e seus callbacks, incluindo publicação; não é decoder puro |
| accumulator_lock_wait | Antes de AcquireSRWLockExclusive até imediatamente após adquirir; inclui instrumentação |
| oldest_capture_entry_age / newest_capture_entry_age | Timestamp da entrada mais antiga/recente pendente até Take |
| oldest_before_unlock_publication_age | Marca após atualizar o acumulador, ainda sob o lock, até Take |
| directinput_get_device_state | Entrada/saída do GetDeviceState do proxy, incluindo retornos de erro/nativo |
| raw_burst | Processamento do evento atual, drenagem, notificação e atendimento do tick de controle |

São histogramas **cumulativos**, com média por soma/contagem, mediana/P95/P99 como
limites superiores de buckets log2 e máximo observado. Os valores são quantizados
em microssegundos inteiros; operações menores que 1 us podem cair em zero. Isso não
significa latência zero. Soma saturada é sinalizada e a média passa a -1.
Snapshots ao vivo são aproximados entre campos; snapshots sem produtores ativos
têm soma/contagem coerentes, salvo saturação. Pontos de medição sequenciais podem
ter diferenças de overhead; não subtrair métricas como se fossem um único snapshot.
Timestamp de entrada no software não é timestamp físico do sensor.

O timer de 16 ms atende foco/cursor; movimentos seguem WM_INPUT e são entregues
sem esperar o tick. Seu custo em idle não pôde ser medido no Windows, portanto foi
preservado. A thread segue GetMessage bloqueante e prioridade normal. Wakeups de
mensagens e ticks de foco são contados quando estatísticas estão ligadas.
Não há busy waiting, afinidade forçada ou alteração global de timer.

### Trace angular opcional

Debug.LogCameraSamples=1, com Debug.Enabled=1, habilita snapshots no momento da
entrega DirectInput. O padrão e o perfil testing mantêm essa opção em zero.
Os logs incluem frequência QPC, ticks, ID do consumidor, counts X/Y, câmera/modo,
yaw/pitch em radianos, FOV em graus, aspect e timestep do jogo. Timestep não é
rotulado como segundos/FPS. Campos/endereço fixos vêm do Plugin-SDK; leituras
falhas, índice mudando ou dados não finitos rejeitam o snapshot sem parar o Core.

A fila fixa de 1024 traces é protegida e não bloqueia aguardando espaço. Overflow
conta camera.trace_dropped, sem descartar entrada do mouse. O writer usa 100 ms
nesse modo, fora da thread de entrada. O teto de log de 1 MiB foi preservado:
faça capturas curtas e reinicie entre cenários. Desligue o probe para perfis de
latência/CPU. O probe não reproduz movimentos nem fornece validação angular automática.

## Campanha comparativa única

Três versões compiladas com o mesmo GCC -O3 e o mesmo harness: fonte original
HighPollingRateFix 1.0.7, baseline 0.5.0 e fonte 0.6.0 final. O upstream só usa um
alias de namespace clock para coexistir com o runtime do host; seus bytes originais
não foram reescritos. APIs Windows, Interlocked e SRW são **doubles no Linux**.
Não são comparações de desempenho nativo, estabilidade equivalente ou latência física.

Há seis cargas nominais (125/500/1000/2000/4000/8000), dois caminhos, warm-up fixo e
101 amostras por carga. Não houve repetição da campanha para buscar números melhores.
O caminho direto chama AccumulateMouse; o de fila executa RawInputThread sobre FIFO
simulada, incluindo leituras atuais/buffered e controle pendente. Mesmos X/Y, botões
com latch e scroll vertical; totais assinados e término da fila foram verificados.
Scroll horizontal e x86/WOW64 são cobertos separadamente pelos testes, não pelo recorte
comparativo comum do upstream.

Recorte da fila simulada; tempos médios em ns por relatório:

| Hz nominal | Original 1.0.7 | 0.5.0 | 0.6.0 | Redução de tempo vs 0.5 | Leituras individuais por rajada 0.5 → 0.6 |
| --- | --- | --- | --- | --- | --- |
| 125 | 46.780 | 45.427 | 47.890 | -5.42% | 2 → 1 |
| 500 | 45.883 | 52.814 | 47.470 | 10.12% | 5 → 2 |
| 1000 | 45.875 | 47.561 | 46.942 | 1.3% | 10 → 3 |
| 2000 | 45.734 | 46.913 | 50.379 | -7.39% | 20 → 5 |
| 4000 | 47.329 | 79.359 | 52.796 | 33.47% | 39 → 10 |
| 8000 | 48.591 | 56.803 | 48.535 | 14.56% | 78 → 20 |

Valor negativo indica cenário mais lento. Não se afirma desempenho igual/superior
em todas as cargas: houve piora medida em 125 e 2000 no modelo de fila e em algumas
cargas do caminho direto. Uma campanha não resolve a variabilidade; os resultados
foram mantidos e não motivaram nova rodada. A 8000, leituras individuais caíram de
78 para 20 por rajada e chamadas de GetMessage de 79 para 21 no modelo. Chamadas
buffered passaram de 78 para 79, incluindo sondagem de término. Não são contagens
medidas no Windows real.

CSVs completos registram média/P95/P99 das médias por amostra, tempo por rajada,
CPU do processo por relatório, APIs simuladas, controles e integridade. P95/P99
não representam a latência individual dos relatórios. Não houve produção de
movimentos duplicados/perdidos nos totais verificados; não se infere perda zero
fora dos testes ou no sistema operacional.

A passada instrumentada 0.6.0, separada da medição sem diagnóstico, é parte desta
mesma campanha: 10000 publicações/consumos imediatos no mesmo thread. Seus tempos
quantizados e snapshots estão em `validation/benchmarks/0.6.0-timings.log`.
Ela não mede espera por frame, contenção nativa, CPU idle, GetDeviceState real ou
mouse-to-photon. Não há alegação de ganho dessas latências.

## Validação final e compilação

- **11/11 grupos** da única regressão final aprovados, em 30,88 s.
- Todos os testes anteriores foram preservados; o novo grupo cobre falha de leitura
  consumida, 700 relatórios em múltiplos lotes, fallback após prefixo válido,
  atendimento de controle, histogramas/saturação, idade/reset e SensFix por referência.
- Tests adicionais de probe cobrem reads, troca de câmera, dados inválidos, FIFO,
  overflow e parsing da nova opção; relógio real do projeto foi testado com APIs
  simuladas e publicação/leitura concorrentes.
- Testes de captura/proxy usam fonte de produção com fronteiras Win32/COM explícitas;
  não validam drivers, ABI ou estabilidade no GTA. Os testes de leitura de câmera
  usam memória simulada, não o processo GTA.
- **9/9 testes adversariais do verificador PE** aprovados.
- Build limpo CMake 4.5.1 / MinGW-w64 GCC 14-posix / Windows x86 Release:
  **uma tentativa**, zero erros e zero warnings no log, com flags estritas do projeto.
- Novo ASI PE32 DLL i386, ASLR/NX ativos, relocations e recursos de versão presentes,
  versão fixa 0.6.0.0 / string 0.6.0-dev; sem exports inesperados.
- Dependências estáticas importadas: KERNEL32.dll, msvcrt.dll, USER32.dll;
  runtimes GCC/C++ vinculados estaticamente. Imports não certificam runtime alvo.
- Smoke-tests Windows/GTA/SA-MP: **NOT RUN**, registrados como pendentes.

SHA-256 do ASI: `cca4b3c2878f87ec19d8d69ec5e0e34142b5941d46fcee73c50b3c745c9871a3`.
Fonte congelado corresponde à regressão e ao binário final; não houve correção
após a regressão. Evidências em `validation/`, origem em `BUILD_PROVENANCE.json`
e hashes de entrega em `SHA256SUMS`. Referências técnicas com URLs/SHA em
`validation/research-sources.json`; fontes externos de pesquisa não são redistribuídos.

## Arquivos de código/build alterados ou adicionados

- `.github/workflows/ci.yml`
- `CMakeLists.txt`
- `src/camera_probe.h`
- `src/clock.cpp`
- `src/config.cpp`
- `src/config.h`
- `src/input_timing.h`
- `src/latency_metrics.h`
- `src/logger.cpp`
- `src/logger.h`
- `src/logger_windows.cpp`
- `src/mouse_device.cpp`
- `src/raw_input.cpp`
- `src/sensitivity_fix.cpp`
- `src/sensitivity_fix.h`
- `src/version.h`
- `tests/benchmarks/pipeline_benchmark.cpp`
- `tests/support/windows.h`
- `tests/unit/advanced_input_tests.cpp`
- `tests/unit/camera_probe_tests.cpp`
- `tests/unit/clock_timing_tests.cpp`
- `tools/run_060_benchmark.py`
- `tools/run_advanced_tests.py`

Também atualizados: INIs, README, CHANGELOG, créditos e proveniência. Configuração
retrocompatível SchemaVersion=2; nova chave real Debug.LogCameraSamples=0.
MIT e arquivos originais de terceiros preservados. Sem Game Version Detection,
hash do executável, tabelas alternativas ou opções de versão do GTA.

## Procedimento de validação no SA-MP

1. Testar o INI padrão no computador do relato histórico: X/Y, botão direito/mira,
   cliques curtos/laterais, scroll, foco, Alt+Tab e menus. Guardar log novo com a versão.
2. Repetir com BufferedInput=1: 125/500/1000/2000/4000/8000 Hz, diagonais e rajadas,
   x86/WOW64, unplug/replug e dois mouses segurando botões. Verificar registros,
   fallback, overlays e ausência de estados presos. Não ativar outros experimentos ainda.
3. Para latência/CPU, manter LogCameraSamples=0; usar estatísticas opcionais e uma
   medição nativa externa de CPU/idle/contenda. Comparar diagnóstico ligado/desligado
   e separar custo de captura, espera por frame e mouse-to-photon.
4. Para câmera, usar sessão privada, posição/modo/FOV/zoom estáveis e um consumidor
   identificado. Ativar LogCameraSamples=1 em capturas curtas. Relacionar counts de
   uma entrega às observações seguintes; o trace não marca o fim da atualização da
   câmera. Descartar transições, snaps externos, clipping vertical e logs truncados.
   Confirmar as observações com instrumento/visualização angular em jogo.
5. Testar SensFix isoladamente, valores neutros/independentes/LinkAxes, menu e inversão;
   movimentos pequenos, lentos, rápidos e diagonais. Repetir sem/com SilentPatch e
   outros SensFix, registrando sites reconhecidos, recusa e restauração segura.
6. Comparar ângulo por mesma sequência de counts em 30/60/90/120/144/165/240/360/500 FPS
   e FPS variável, para câmera livre, mira terceira/primeira pessoa, sniper, níveis
   de zoom e veículos. Repetir com HighFpsFixes, sem atribuir timestep ao ramo errado.
7. Comparar 1024x768, 1280x1024, 1280x720, 1920x1080, 1920x1200, 2560x1440,
   2560x1080, 3440x1440, 3840x2160 e 5120x1440 (incluindo as seis proporções propostas).
   Registrar FOV/aspect/zoom, rotação e mods de widescreen; distinguir deslocamento
   visual de ângulo. Só então definir contratos de patch específicos por câmera.

A limitação ambiental impede finalizar as correções angulares/FPS/aspect nesta
execução. A entrega foi encerrada após congelamento, verificações e empacotamento,
sem transformar essas pendências em nova investigação ou implementação.
