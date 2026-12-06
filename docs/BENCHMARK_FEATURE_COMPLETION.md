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

Execução47526365829, MSVC19.44.35230 Release x86,5rodadas/101amostras. As258linhas de summary.csv foram recuperadas das anotações e conferidas byte a byte contra SHA-256 `ca5c11407617ce43b0d746c4f18042e2d8c573534fa887b3c9d42b8bf694eac9`. Fonte/dados em validation/feature-completion/ci-47526365829. Este snapshot precede as últimas correções frias de ownership/encerramento; a medição final deve ser consultada no artefato correspondente.

Médias normalizadas em ns/relatório, lote1000, diagnóstico off:

| Caminho | Baseline0.10 | Candidato77b | Observação |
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
