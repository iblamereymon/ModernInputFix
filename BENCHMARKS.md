# Campanha 0.10.0-dev

Resultado final: CI 47150273528, MSVC 19.44.35230 x86 /O2 /MT. Cinco rodadas com 42 workloads por versão. Resumos/520 comparações e hashes em validation/0.10.0/native-msvc/. Há 25 métricas adversas preservadas; CPU curta abaixo da resolução é inconclusiva. Timestamp real: 56,135/55,963/35,744 ns nas versões 0.8/0.9/0.10. Camera update: 1,1/1,1/27,4 µs — custo de segurança explícito, não aceleração frente à 0.9. Tabelas completas/limites em docs/REPORT_0_10_0.md.


O runner tools/run_010_benchmarks.py compara commits fixos 0.8/0.9 e bytes congelados 0.10, com cinco rodadas e 101 amostras por workload. No MSVC usa /O2 /MT x86, QPC e SRW/CV reais; demais fronteiras são doubles explícitos. CPU é GetProcessTimes, não std::clock MSVC. Há seis perfis, sete tamanhos de burst, CSVs brutos validados e microbenchmark separado de clock. Percentis representam médias de bursts, não latência física. Todos os resultados adversos são preservados. Resultados atuais e qualificação estão em docs/REPORT_0_10_0.md; resultados de campanhas anteriores abaixo pertencem às respectivas toolchains/ambientes e não são comparação direta com MSVC.

# Benchmarks — 0.9.0-dev contra 0.8.0-dev

Cinco rodadas com ordem intercalada e compilador/fixture idênticos, sem pacing físico, em Cloud Linux compartilhado. A mediana entre rodadas descreve custo médio por relatório de cada burst. Percentis são de médias de bursts. Os valores adversos foram preservados. A proteção de época adiciona uma leitura atomic64 por relatório e uma comparação por slot; o custo Windows x86 precisa de medição própria.

| Caminho | Relatórios/burst | 0.8 ns/relatório | 0.9 ns/relatório | Variação % |
|---|---:|---:|---:|---:|
| capture_accumulate | 125 | 39.447 | 44.928 | +13.89 |
| capture_accumulate | 250 | 39.127 | 38.506 | -1.59 |
| capture_accumulate | 500 | 38.648 | 40.645 | +5.17 |
| capture_accumulate | 1000 | 38.878 | 40.341 | +3.76 |
| capture_accumulate | 2000 | 38.530 | 39.149 | +1.61 |
| capture_accumulate | 4000 | 37.555 | 38.685 | +3.01 |
| capture_accumulate | 8000 | 37.530 | 38.810 | +3.41 |
| queued_fake_win32 | 125 | 44.370 | 44.453 | +0.19 |
| queued_fake_win32 | 250 | 43.718 | 44.003 | +0.65 |
| queued_fake_win32 | 500 | 45.444 | 44.132 | -2.89 |
| queued_fake_win32 | 1000 | 44.745 | 43.190 | -3.48 |
| queued_fake_win32 | 2000 | 43.955 | 45.072 | +2.54 |
| queued_fake_win32 | 4000 | 43.182 | 46.799 | +8.38 |
| queued_fake_win32 | 8000 | 43.184 | 44.834 | +3.82 |

CSV completo com P50/P95/P99, CPU, throughput, integridade e ambiente em validation/0.9.0/benchmarks/. Reprodução por python3 tools/run_090_benchmarks.py --rounds 5. Contenção nativa, alocações, polling físico e mouse-to-photon não avaliados. Relatório em docs/REPORT_0_9_0.md.

## Campanha histórica 0.8.0-dev

# Benchmarks — ModernInputFix 0.8.0-dev

## Método e reprodução

Cinco snapshots de fonte: upstream HighPollingRateFix v1.0.7, ModernInputFix 0.5/0.6/0.7/0.8. Todos recompilados com g++ 14.2.0, C++17, -O3, mesmo fixture e mesmos doubles Win32/SRW. A 0.7 fornecida está preservada em `validation/0.8.0/baseline070`; o runner histórico 0.7 agora aponta para esse snapshot, não para o fonte corrente.

```
python3 tools/run_080_benchmarks.py --rounds 5
```

Workloads não ritmados: 125, 250, 500, 1000, 2000, 4000 e 8000 relatórios por burst. Cada workload/versão/rodada tem warm-up de 1000 relatórios e 101 amostras. As versões são intercaladas em ordem pseudoaleatória reproduzível (seed 8080), registrada em scope.json. Não há afinidade, prioridade de tempo real nem espera para preencher lote. Não são polling rates físicos.

Os caminhos executam `AccumulateMouse` diretamente ou o loop de captura com fila FIFO simulada. X/Y, wheel e latch devem passar nas assertions antes de emitir cada linha. A mistura contém movimento em todos os relatórios, transições de botão e wheel em 15% deles. O teste de lookup separado mede movimento sem transições, dispositivos repetidos e round-robin, populações 1/8/64; 101 amostras de 100.000 relatórios por combinação/rodada.

Média e percentis são ns/relatório derivados do custo médio de cada burst, não percentis de latência de cada relatório físico. CPU é tempo de processo do harness. Throughput é o recíproco do custo de workload. Custo por burst, chamadas individuais/buffered, iterações do loop e progresso de controle constam nos CSVs. Não foram medidos wakeups reais, contenção SRW Windows, ETW, carga idle nativa, sensores, mouse-to-photon, FPS ou frametime do jogo.

## Reprodução das regressões

O baseline inicial reexecutou o runner 0.7 e preservou todas as saídas em `validation/0.8.0/baseline-benchmarks`. Houve forte ruído: captura 8000 deu 43,356 ns na 0.6 e 79,050 na 0.7; queued 8000 deu 92,087 e 103,123. No lookup de um dispositivo, a piora histórica não se repetiu (9,666→8,328 ns de mediana). Isso impede atribuir os percentuais históricos inteiros ao algoritmo.

Duas campanhas de cinco rodadas foram executadas. A primeira está em `benchmarks-campaign-1`; a final repete o pipeline depois da mudança do diagnóstico de lote inválido e amplia lookup para alternância de dispositivos. Não se descartaram resultados desfavoráveis nem se escolheu a melhor execução. As tabelas abaixo usam **mediana das médias de cinco rodadas**, salvo coluna explicitamente identificada. As faixas exibem menor/maior média de rodada. Não foi calculado intervalo formal de confiança; diferenças com sobreposição não provam ganho universal.

## Comparação em 8000 relatórios

| Versão | Capture média | Capture mediana de burst | Queued média | Queued P95 | Queued P99 |
|---|---:|---:|---:|---:|---:|
| upstream-1.0.7 | 36.657 | 34.398 | 48.361 | 56.840 | 72.377 |
| 0.5.0 | 42.991 | 40.578 | 44.692 | 48.766 | 66.858 |
| 0.6.0 | 40.561 | 39.301 | 46.878 | 51.312 | 64.554 |
| 0.7.0 | 42.893 | 40.749 | 46.729 | 53.833 | 63.210 |
| 0.8.0 | 37.869 | 36.080 | 42.533 | 51.218 | 65.566 |

## Todos os workloads 0.7→0.8

| Caminho | Relatórios | 0.7 média | 0.8 média | Redução observada | Faixa 0.7 | Faixa 0.8 |
|---|---:|---:|---:|---:|---:|---:|
| capture_accumulate | 125 | 45.648 | 44.554 | 2.40% | 41.320–52.386 | 39.024–49.013 |
| capture_accumulate | 250 | 42.146 | 39.341 | 6.66% | 41.477–45.992 | 37.113–43.250 |
| capture_accumulate | 500 | 41.854 | 39.506 | 5.61% | 41.695–43.791 | 37.629–77.220 |
| capture_accumulate | 1000 | 43.293 | 38.337 | 11.45% | 41.669–46.167 | 37.034–39.182 |
| capture_accumulate | 2000 | 43.190 | 39.058 | 9.57% | 41.287–44.900 | 37.818–42.389 |
| capture_accumulate | 4000 | 42.346 | 38.193 | 9.81% | 40.728–46.794 | 37.181–43.650 |
| capture_accumulate | 8000 | 42.893 | 37.869 | 11.71% | 42.180–57.067 | 36.180–39.388 |
| queued_fake_win32 | 125 | 47.301 | 44.133 | 6.70% | 46.796–100.611 | 43.062–45.081 |
| queued_fake_win32 | 250 | 50.089 | 42.360 | 15.43% | 45.494–62.595 | 41.658–75.679 |
| queued_fake_win32 | 500 | 48.031 | 42.957 | 10.56% | 46.456–50.486 | 41.120–71.392 |
| queued_fake_win32 | 1000 | 47.876 | 42.218 | 11.82% | 45.717–52.320 | 41.461–63.627 |
| queued_fake_win32 | 2000 | 46.491 | 45.907 | 1.26% | 45.731–48.317 | 41.295–64.930 |
| queued_fake_win32 | 4000 | 47.220 | 44.996 | 4.71% | 46.408–48.304 | 41.632–75.086 |
| queued_fake_win32 | 8000 | 46.729 | 42.533 | 8.98% | 46.243–47.056 | 41.979–44.882 |

## Lookup e caminho comum

A otimização efetiva retorna cedo quando não há transição de botão/wheel, conservando o estado held agregado. Remove também a consulta redundante de `used` no cache hit: `Remove` já invalida o índice antes da reutilização; ClearInput/ResetMotion não removem slots. A segurança de reutilização foi preservada nos testes de hotplug/cache. Não se adicionou hash table: o cache hit domina o caso comum e a busca limitada permanece adequada quando há troca.

Valores abaixo: mediana das medianas de rodada, ns/relatório.

| Dispositivos | Padrão | 0.6 | 0.7 | 0.8 | Faixa 0.8 |
|---|---|---:|---:|---:|---:|
| 1 | repeated | 7.772 | 8.112 | 6.157 | 6.094–6.355 |
| 1 | round_robin | 7.556 | 8.304 | 6.186 | 6.085–8.109 |
| 8 | repeated | 9.734 | 8.092 | 6.096 | 6.085–6.369 |
| 8 | round_robin | 8.564 | 9.923 | 6.101 | 6.087–6.235 |
| 64 | repeated | 35.559 | 8.082 | 6.104 | 6.087–6.217 |
| 64 | round_robin | 20.821 | 21.328 | 17.833 | 17.700–18.189 |

O pipeline também deixa de consultar QPC quando o limite duro de lotes já exige yield: são 4 consultas no cap de 4 lotes (início + três fronteiras), em vez de 5. O teste chama a drenagem real e verifica contagens/clock; não estima o custo do QPC Windows a partir do clock do host. Os alvos de 250/1000 us e a política 4/8/16 não foram retunados sem medições nativas que justificassem novos valores.

Os resultados sustentam uma redução reproduzível do overhead de lookup/movimento neste harness e melhorias observadas do pipeline, sem atribuir toda a variabilidade histórica a uma causa única. As tabelas completas incluem upstream e todos os workloads; não se anuncia aumento de FPS ou redução de input lag total.

## Precisão e outras métricas

A cobertura de câmera contém 1650 combinações matemáticas de cinco ganhos, cinco FOVs, 11 cadências e seis aspectos; 245 cenários executam captura/consumo com FPS variável e dois consumidores. Outros 1000 casos executam fragmentos x87 em QEMU, usando alvos/operandos planejados pelo código de produção. Não são medições angulares do GTA.

Resultados nativos Windows, simulações ritmadas representativas de latência física e ETW não foram executados. Os relógios/filas dos doubles não permitem extrapolar seus custos para hardware. Os relatórios históricos 0.6/0.7 foram preservados em docs/history; seus números pertencem a campanhas e ambientes diferentes.
