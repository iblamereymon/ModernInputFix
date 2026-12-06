# Benchmark before/after — Feature Completion

Comparação requerida: baseline main 0.10.0-dev `371d4e9184c4f2d8c7553a9d300251542466639e` e candidato 0.11.0-dev congelado do HEAD. Este documento define o procedimento; os resultados são os arquivos CSV/JSON da campanha correspondente ao commit do CI, não números estimados.

No Developer Command Prompt MSVC x86:

```bat
python tools/run_feature_completion_benchmarks.py --build-dir build/feature-completion/bench/native
```

Mesmos fixtures, compilador, flags `/O2 /MT`, arquitetura x86, QPC e SRW reais. Cinco rodadas intercaladas; 101 amostras por burst/carga, aquecimento e tamanhos 125/250/500/1000/2000/4000/8000. São cargas de relatórios por cenário, **não dispositivos físicos nesses polling rates**. Contenda usa 1/4/8 consumidores, threads/eventos Windows e joins limitados. Cada perfil executa num processo novo, com StartDiagnostics real de cada fonte; o boundary de arquivo/writer é controlado e não mede I/O de disco. Parsing/acumulação/consumo vêm da produção, sem algoritmos clonados.

`scope.json` registra fontes, hashes, compilador/VM, fronteiras, parâmetros, variabilidade e métricas não avaliadas. `raw-samples.csv`, `raw-diagnostics-cpu.csv`, `camera-samples.csv`, `round-results.csv`, `summary.csv` e `comparison.csv` conservam amostras e resultados adversos. `evidence-sha256.json` protege os arquivos. O validador rejeita linhas faltantes/duplicadas, integrais incorretas e diagnósticos pedidos mas inefetivos. `--host-smoke` valida fixture/schema em Linux e não produz uma prova de desempenho Windows.

Tempo interno não mede sensor, fila completa do sistema nem mouse-to-photon. Threads/locks/QPC nativos não tornam as fronteiras Win32 modeladas uma captura física. CPU de thread/campanha não equivale a utilização CPU do jogo. P99.9, cache misses, alocações, contenção em hardware e latência física só podem ser afirmados se a campanha registrar uma medição apropriada; caso contrário, não avaliados. Runners compartilhados têm variabilidade; mudanças pequenas ou sobrepostas não são ganhos comprovados.

As comparações históricas 0.8/0.9/0.10 permanecem preservadas. Os runners históricos rejeitam uma árvore com versão diferente, evitando rotular 0.11 como 0.10. Não se misturam resultados MSVC/MinGW como evidência de otimização.

## Primeira campanha completa — snapshot77b9073

Execução47526365829, MSVC 19.44.35230 Release x86,5rodadas/101amostras. As258linhas de summary.csv foram recuperadas das anotações e conferidas byte a byte contra SHA-256 `ca5c11407617ce43b0d746c4f18042e2d8c573534fa887b3c9d42b8bf694eac9`. Fonte/dados em validation/feature-completion/ci-47526365829. Este snapshot precede as últimas correções frias de ownership/encerramento; a medição final deve ser consultada no artefato correspondente.

Médias normalizadas em ns/relatório, lote1000, diagnósticos desativados:

| Caminho | Baseline 0.10 | Candidato77b | Observação |
|---|---:|---:|---|
| Evento individual | 949,55 | 985,25 | Aumento observado |
| Burst individual | 119,76 | 141,98 | Aumento observado |
| Burst buffered | 99,92 | 118,93 | Aumento observado |
| Concorrente,1consumidor | 121,52 | 233,33 | Aumento observado |
| Concorrente,4consumidores | 248,09 | 293,68 | Aumento observado |
| Concorrente,8consumidores | 408,96 | 485,07 | Aumento observado |

Com falha do sink e as mesmas solicitações, o burst buffered passou de315,89 para120,28ns/relatório: a política foi corrigida para cessar coleta sem writer; isso não é uma comparação com diagnósticos efetivos equivalentes. Update de câmera sem mudança:23,85→24,53µs; retirada local7,41→7,59ms e handover28,83→27,86ms, estes dois com uma observação por rodada, sem percentis de cauda.

Não há redução geral comprovada. Aumento normal foi mantido visível; não foram removidas verificações para alterar o placar. Existem novos custos de segurança/coleta, mas sem profiling de estágio/ETW não se atribui cada diferença a uma instrução. O microprobe47527732178 observou diferença de frações de ns em loads amortizados e não justificou alterar os tokens64. A latência física e o impacto de FPS permanecem não avaliados.

O fixture força os caminhos internos Raw em ambas as fontes. A baseline recusava os formatos padrão SDK com GUID de botão nulo; portanto estes números não representam uma comparação A/B do fluxo efetivamente escolhido pelo GTA.

## Campanha final — commit 04e588a

[Execução 47606074525](https://github.com/iblamereymon/ModernInputFix/actions/runs/47606074525), quatro jobs aprovados. MSVC 19.44.35230 Release x86, /O2 /MT, cinco rodadas e 101 amostras por workload. [Dados arquivados](../validation/feature-completion/ci-47606074525/summary.csv), 258 linhas, SHA-256 `18313144f2f4b07fcaa2206c620057303b938a263a5a70a70c70b36f99a8e1f9`. O artefato Release contém todos os CSVs brutos, CPU, percentis, dispersão, comparison.csv, scope.json e manifesto de hashes.

Lote 1000, diagnósticos desativados, ns/relatório. P99 é percentil das médias de bursts, não latência individual nem física:

| Caminho | Média 0.10 | Média 0.11 | P99 0.10 | P99 0.11 |
|---|---:|---:|---:|---:|
| event, 1 consumidor(es) | 768.33 | 798.45 | 828.90 | 879.00 |
| individual_burst, 1 consumidor(es) | 87.26 | 96.97 | 94.90 | 104.30 |
| buffered_burst, 1 consumidor(es) | 70.40 | 85.28 | 78.20 | 93.40 |
| contended, 1 consumidor(es) | 92.01 | 101.62 | 98.50 | 112.00 |
| contended, 4 consumidor(es) | 188.64 | 215.34 | 197.60 | 229.90 |
| contended, 8 consumidor(es) | 297.95 | 349.81 | 332.50 | 375.90 |

Foram registradas 735 células comparativas adversas (métricas correlacionadas; não são essa quantidade de bugs ou testes estatísticos independentes). Os dados mantêm os aumentos de custo; não se afirma ganho geral ou regressão física de input lag. A política após falha do sink mudou deliberadamente e deve ser avaliada separadamente. Tokens64 e verificações de segurança foram preservados. Métricas de estágio/ETW, alocações, cache misses, dispositivo físico e impacto no jogo continuam não avaliados; CPU interna e todas as amostras disponíveis estão nos arquivos, com NA explícito quando sem resolução.

A campanha 47605300241 em 84217a3 também foi preservada. As diferenças entre campanhas no runner compartilhado não substituem a comparação intercalada dentro de cada campanha. O fixture força o caminho interno Raw mesmo na baseline que recusava o descriptor SDK; não representa A/B do dispatch efetivo do GTA.
