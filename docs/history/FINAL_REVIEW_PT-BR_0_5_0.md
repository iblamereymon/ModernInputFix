# ModernInputFix 0.5.0-dev — relatório técnico final

## Resultado e execução

Continuação direta do ZIP 0.4.0-dev fornecido. Implementação e revisão direcionadas,
sem subagentes ou auditorias recursivas. Código congelado antes da compilação e da
regressão final; os hashes de `validation/code-freeze.json` permaneceram idênticos.
Uma tentativa de build Release, uma rodada completa de regressão (10/10 grupos),
zero erros e zero warnings no log de compilação. Não houve alteração de código
após essa validação, nem criação de ZIP intermediário.

A entrega contém um ASI novo 0.5.0, não reutilizado da 0.4.0. Windows nativo,
GTA e SA-MP não estão disponíveis: os testes reais são pendentes. Nenhum novo log
0.4.0 foi fornecido; o relato histórico 0.3.1 não prova uma falha desta versão.

## Otimizações implementadas e gargalos

| Componente | Evidência / alteração | Preservação e limite |
| --- | --- | --- |
| Dispositivos físicos | `Held()` percorria 64 estados a cada consulta, inclusive movimento puro; agora consulta agregado em O(1), atualizado por referências por botão | Somente a thread de captura altera o estado; down/up repetidos, chegadas duplicadas e remoção de um mouse mantêm os demais |
| Decodificador | A segunda passagem repetia as validações já concluídas; agora a primeira valida o lote inteiro e a segunda apenas emite | Sem prefixo emitido em lote inválido, ordem e X/Y/botões/scroll preservados; buffer deve permanecer imutável durante o callback |
| Alinhamento | Passos intermediários validam o padding antes da soma | Evita wrap de size_t x86; último pacote não exige padding final |
| Acumuladores | Movimento sem press não escreve latch físico; leitura sem latch pendente não zera 64 entradas | Mesmo SRW por consumidor, backlog INT64, saturação e resto LONG; sem lock-free ou nova afinidade |
| Diagnóstico | Agregação saturante por quantidade e novas métricas opcionais | Atômicos, sem alocação ou disco no caminho de entrada; escrita pela thread já existente |

A máscara que exclui consumidores inativos já existia e foi preservada. Não há
medição nativa de false sharing ou contenção que justifique ampliar estruturas ou
trocar os locks. O contrato de SetEvent e de handles duplicados foi mantido.

## Buffered Raw Input e eficiência da thread

O caminho mantém um buffer fixo de 4096 bytes alinhado a 8. Com pacotes de mouse
usuais, cabem 102 registros x86 de 40 bytes ou 85 registros WOW64 de 48 bytes.
O WM_INPUT retirado por GetMessage continua sendo lido individualmente; somente
os registros ainda enfileirados vão para GetRawInputBuffer. Nenhum atraso para
acumular relatórios foi introduzido. O decodificador foi aprimorado sem reescrever
o registro, a thread ou a política de drenagem.

Falha da API desativa buffered e preserva o caminho GetRawInputData. Lote inválido
já consumido não é reproduzido: a captura é marcada com falha, para o fallback
nativo existente. As duas situações são distintas e cobertas por testes.
Não há crescimento de buffer/alocação a cada relatório, nem cálculo de tamanho
baseado no pcbSize retornado. Os layouts x86/WOW64 continuam separados.

A thread permanece bloqueada em GetMessage, com prioridade normal, manutenção
periódica e tick de foco/cursor já existentes. Não se removeu o timer de 16 ms:
seu custo em idle e sua necessidade no Windows precisam de medição nativa.
Não foram adicionados busy wait, afinidade, prioridade real-time ou timeBeginPeriod.
O progresso de mensagens de controle e o limite de rajada anteriores foram mantidos.

Fontes primárias consultadas nesta execução:
[GetRawInputBuffer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer)
e [Raw Input Overview](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input).
A leitura individual do evento atual e o layout/alinhamento WOW64 seguem esses
contratos; sua validação com dispositivos reais continua necessária.

## SensFix, FPS e aspect ratio

`src/sensitivity_fix.cpp` foi revisado e preservado byte a byte. Mantém os
multiplicadores independentes, LinkAxes, leitura das variáveis originais para
acompanhar o menu e reconhecimento de operandos já corrigidos. Os patches validam
instruções/operandos locais, coordenam threads e restauram somente os sites próprios.
Isso não é identificação da versão ou hash do executável.

SensFix está experimental e desativado. Igualar os escalares X/Y não comprova
igualdade angular: câmera livre, mira em terceira/primeira pessoa, sniper e veículos
podem aplicar outros coeficientes, FOV, zoom e inversão. Patches de terceiros
reconhecidos são preservados; alterações desconhecidas devem recusar o módulo.
A revisão local não comprova compatibilidade com todas as combinações de mods.

No caminho Raw Input → acumulador → proxy, os counts relativos não são multiplicados
por delta time, timestep, FPS, resolução ou proporção da tela. O novo teste preserva
os mesmos totais ao consumir 8000 relatórios em cadências 30/60/120/144/240/8000.
É prova de conservação de counts no plugin, não da rotação da câmera ou do FPS desbloqueado.

CTimer/timestep/câmeras não foram alterados. A documentação histórica
`docs/CAMERA_RESEARCH.md` registra referências e limitações por modo. A tentativa
de reabrir os fontes externos de câmera/SilentPatch nesta execução não foi acessível;
não foi tratada como confirmação nova. Sem GTA/HighFpsFixes e medições de ângulo,
não foi confirmada causa que autorize uma correção de FPS ou aspect ratio.
Não há compensação arbitrária, smoothing, aceleração, interpolação ou predição.

## Diagnósticos opcionais

`Debug.LogInputStatistics=0` permanece padrão. O perfil testing preserva o diagnóstico
ligado, sem ativar os experimentos de captura/sensibilidade. As novas métricas usam
`count` como soma saturada em UINT_MAX por intervalo de drenagem:

| Evento | Unidade / interpretação |
| --- | --- |
| raw.reports / raw.estimated_reports_per_second | Relatórios de mouse aceitos em foreground; taxa estimada, não certificação do sensor |
| raw.individual_api_calls / raw.buffered_api_calls | Chamadas às APIs, inclusive tentativas com erro |
| raw.buffered_reports / raw.buffered_batches | Registros de mouse válidos emitidos / lotes não vazios recebidos; last_code do lote é sua quantidade de registros |
| raw.non_mouse_reports / raw.discarded_buffered_records | Outros tipos válidos / todos os registros de um lote inválido rejeitado antes da emissão |
| raw.batch_processing_microseconds / raw.batch_timing_samples | Soma de microssegundos instrumentados da API + processamento / amostras com relógio válido; somente lotes não vazios |
| raw.absolute_x_counts / raw.absolute_y_counts | Soma dos módulos dos deslocamentos normalizados recebidos |
| consumer.absolute_x_counts / consumer.absolute_y_counts | Soma dos módulos dos deslocamentos entregues, agregada sobre todos os consumidores |
| consumer.active_count, raw.accumulator_overflow, raw.buffer_failed | Consumidores ativos, overflow e falhas; eventos anteriores preservados |

Magnitudes não são um balanço direto de perdas: movimentos opostos podem cancelar
antes do consumo, e consumidores recebem cópias independentes. Integridade é aferida
pelos testes com totais assinados. Tempo instrumentado não é mouse-to-photon;
os contadores não fornecem P95/P99 de latência nativa. Não há telemetria externa.

## Campanha comparativa única

Mesmo harness, compilador g++ -O3, fontes reais do decodificador + PhysicalDevices
0.4.0 e 0.5.0, execução sem cadência física no Linux. Uma campanha, 24 configurações
por versão (seis taxas nominais, dois layouts, lotes 1/64), warm-up fixo e 101 amostras.
A taxa modela número de relatórios por segundo virtual; não houve mouse físico.
Os dois programas verificam contagem, X/Y assinados, wheel e presses previstos.
Cada comparação entre versões usa bytes e condições equivalentes. Lotes 1 e 64
usam padrões de botão diferentes no harness: não comparar esses dois modos entre si.

Recorte WOW64, lote 64; tempos em ns por relatório:

| Hz nominal | 0.4 média | 0.5 média | Redução do tempo | P95 0.5 | P99 0.5 |
| --- | --- | --- | --- | --- | --- |
| 125 | 30.033 | 14.520 | 51.65% | 14.584 | 14.584 |
| 500 | 31.412 | 15.349 | 51.14% | 14.442 | 20.912 |
| 1000 | 30.121 | 14.899 | 50.54% | 14.441 | 16.835 |
| 2000 | 28.859 | 14.645 | 49.25% | 14.527 | 21.221 |
| 4000 | 29.348 | 14.766 | 49.69% | 17.323 | 21.457 |
| 8000 | 31.576 | 14.858 | 52.95% | 17.988 | 20.262 |

P95/P99 são percentis das médias de cada amostra, não percentis da latência de cada
relatório. Todos os resultados, inclusive lotes 1/x86, estão em `validation/benchmarks/`.
CPU registrada é tempo de CPU do processo por relatório no workload contínuo;
não mede consumo em idle. Chamadas Win32 reais = 0 neste benchmark. Operações
estruturais removidas são descritas acima; não há contagem de instruções, medição
de contenção SRW ou relatório de latência nativa. As otimizações de latch não são
exercitadas por este benchmark e não receberam alegação numérica de ganho.

A comparação com HighPollingRateFix 1.0.7 não foi executada: ele não expõe a mesma
pipeline de decodificador/dispositivos para este harness, e Windows nativo não está
disponível. Seu ZIP e manifesto originais permanecem intactos. O resultado histórico
de ~30% do decodificador 0.4.0 é apenas histórico e não foi combinado com esta medição.
Não se anuncia aumento de FPS nem redução de input lag.

## Testes e compilação

- Testes direcionados: estado físico com modelo de referência em 100000 operações,
  todos os 64 dispositivos segurando o mesmo botão, truncamento de cada prefixo de
  lote misto, padding x86/WOW64, latch do botão direito, scroll negativo, rejeição
  de sufixo inválido, métricas saturantes e conservação em seis cadências.
- Primeiro teste de métricas falhou pela ausência da nova API; evidência red preservada.
- Uma regressão final completa: **10/10 grupos**, 32,49 s; inclui todos os grupos
  anteriores, concorrência com quatro consumidores, overflow, hot plug, foco,
  fallback, SensFix, falhas Win32/COM e testes de mutação já existentes.
- Código de captura/proxy real é executado sobre doubles explícitos das APIs no host.
  Isso não certifica ABI, driver ou comportamento do sistema operacional Windows.
- Verificador do PE: **9/9 testes adversariais** aprovados.
- Build limpo: CMake 4.5.1, MinGW-w64 i686 GCC 14-posix, Release, uma tentativa.
  Flags de warning/error do projeto ativas; log sem erros ou warnings.
- PE32 DLL i386; ASLR e DEP/NX ativos; relocations e recursos presentes;
  versão fixa 0.5.0.0 e string 0.5.0-dev. Sem exports inesperados.
- Imports estáticos: KERNEL32.dll, msvcrt.dll, USER32.dll. Runtimes GCC/C++ estáticos.
  Imports não provam que um sistema alvo possui cada função necessária.
- Nenhum Windows smoke-test foi executado; runners registram NOT RUN, sem simular êxito.

SHA-256 do novo ASI: `bad91d1891a74cf0a5a1afb4bebae0792968721ef2fce986899db79dc6998df7`.
Logs, resultados estruturados, detalhes do CTest, map do linker e relatório PE
estão em `validation/`; `BUILD_PROVENANCE.json` identifica entrada e compilação.
`SHA256SUMS` cobre o pacote. Evidências anteriores foram separadas como históricas.

## Arquivos de código/build modificados ou adicionados

- `.github/workflows/ci.yml`
- `CMakeLists.txt`
- `src/device_manager.cpp`
- `src/device_manager.h`
- `src/logger.cpp`
- `src/logger.h`
- `src/logger_windows.cpp`
- `src/raw_buffer.cpp`
- `src/raw_buffer.h`
- `src/raw_input.cpp`
- `src/version.h`
- `tests/benchmarks/core_benchmark.cpp`
- `tests/unit/input_precision_tests.cpp`
- `tests/unit/performance_tests.cpp`
- `tools/run_comparative_benchmark.py`
- `tools/run_performance_tests.py`

Também foram atualizados README, CHANGELOG e os cabeçalhos de versão dos dois INIs.
Nenhuma chave nova de configuração foi criada. Licença MIT, créditos, notices e
fonte de terceiros permanecem preservados.

## Pendências e testes necessários no SA-MP

1. No computador afetado pelo relato 0.3.1, testar primeiro o INI padrão e confirmar
   câmera X/Y, botão direito/mira, clique curto, botões laterais e scroll; coletar log novo.
2. Repetir com BufferedInput=1 em Windows x86 e WOW64: 125/500/1000/2000/4000/8000 Hz,
   diagonais, rajadas e múltiplos mouses. Comparar counts/APIs/CPU e falhas com o padrão.
3. Testar Alt+Tab breve, foco em janela do mesmo processo, overlays, menus, cursores,
   falhas/reaquisição e fallback; nenhum botão deve ficar preso nem registro oscilar.
4. Desconectar/reconectar dispositivo enquanto outro segura botão, e durante movimento;
   verificar estados, latch e ausência de remoção/registro indevido.
5. Habilitar SensFix isoladamente: multiplicadores X/Y, LinkAxes, slider no menu,
   inversão vertical e restauração/recusa segura diante de SilentPatch/outros SensFix.
6. Medir ângulos com mesma sequência de counts/modo/FOV em 30/60/120/144/240 FPS e
   desbloqueado; repetir com HighFpsFixes. Não inferir resultado pelo FPS médio.
7. Para câmera livre, mira terceira/primeira pessoa, sniper e veículos, comparar
   4:3, 5:4, 16:9, 16:10, 21:9 e 32:9, separando ângulo, zoom e projeção visual.
8. Medir latência interna com instrumentos adequados e, separadamente, mouse-to-photon.
   Avaliar CPU idle e contenção com diagnóstico desativado e ativado.

Nenhuma regressão foi detectada nos testes aplicáveis; o funcionamento real ainda
precisa dessas verificações. A execução encerrou após congelamento, validação e
empacotamento, sem reabrir implementação ou iniciar nova campanha.
