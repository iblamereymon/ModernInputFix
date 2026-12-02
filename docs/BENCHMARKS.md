> Documento histórico preservado da base fornecida. Para o estado 0.8.0-dev, consulte [BENCHMARKS.md](../BENCHMARKS.md).

> Current 0.3.1 evidence: 40,000-report/four-consumer integrity regression and proxy/UI
> contract tests pass. No new hardware/FPS/latency benchmark was performed. The 2-million-
> report timing below remains historical 0.3.0 evidence, not a fresh 0.3.1 measurement.

# Measurements and missing benchmarks

No GTA FPS, 1%/0.1% low, P95/P99 frametime, physical polling throughput, total mouse latency,
overlay compatibility or long-session hardware measurement was performed. The requested
three-way GTA original / HighPollingRateFix 1.0.7 / ModernInputFix comparison remains unrun.
No percentage reduction in input lag or FPS gain is claimed.

## Actual synthetic evidence

- Existing raw characterization conserves 952,500 modeled reports across seven nominal rate
  groups and eight sequential consumers. This is input volume, not hardware frequency.
- phase3-evidence/44-extended-stress.log: 2,000,000 `(1,1)` reports, four concurrent consumers,
  exact totals and coherent vectors, controlled in-flight reuse. Host wall 69.453 s, child CPU
  user 91.127 s/system 130.715 s, max RSS 8,576 KiB. These include deliberately contending
  host consumers/mutex doubles and cannot be treated as Win32 production overhead or idle CPU.
- tests/benchmarks/raw_decoder_benchmark.cpp and tools/run_decoder_benchmark.py compare
  native code for the portable WOW64-layout decoder with batches of 1 versus 64. Modeled
  rate labels 125/500/1000/2000/4000/8000/16000 determine event counts (`rate*100`); the loop
  does not sleep or run for 100 real seconds. Both methods assert full X/Y/event conservation.
  Actual CSV is decoder.csv and phase3-evidence/38-decoder-benchmark.log. Example 800,000
  reports: 800,000 decoder calls at batch 1 versus 12,500 at batch 64. Those are decoder
  calls, not Windows API calls. Timings are a single host microbenchmark, no statistical
  hardware comparison. They do not establish GetRawInputBuffer as faster in the game.

Therefore BufferedInput stays 0. The optional real-plugin diagnostic estimates delivered
foreground reports/second and counts individual/buffer API invocations. It cannot prove the
physical device's nominal polling rate, identify all Windows queue losses or measure mouse-to-photon.

## Reproducible native protocol still required

Use the same PC, mouse/firmware/DPI/rate, OS/scales, scene/camera/FPS cap, loader/mod list,
recorded physical/count trace and sampling duration for the three requested configurations.
Measure multiple warm runs: FPS/lows/frametimes P95/P99, process CPU/private memory/handles,
input processing costs/tail/wakeups, physical report/count totals, duplication/loss, diagonal
integrity and prolonged stability. For Windows API batching, capture API call count and
control-message service delay. Distinguish intentional focus discard and finite-storage overflow
from accidental loss. Use external instrumentation for total mouse-to-photon, not internal QPC.
Record hardware/software, raw traces, capture method, run dates and uncertainty alongside results.
