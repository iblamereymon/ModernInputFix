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
