#!/usr/bin/env python3
"""Compare 0.8/0.9 production capture with identical host doubles; unpaced synthetic workloads."""
import argparse
import csv
import hashlib
import io
import json
import pathlib
import platform
import random
import statistics
import subprocess
import tarfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--rounds', type=int, default=5)
args = parser.parse_args()
if args.rounds < 3:
    parser.error('at least three interleaved rounds are required')
root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'build/benchmark090'
out.mkdir(parents=True, exist_ok=True)
baseline_commit = '5dd35a3faa0512925393dd3cfaec9e317e02b187'
baseline = out / 'baseline'
baseline.mkdir(exist_ok=True)
archive = subprocess.check_output(['git', 'archive', baseline_commit, 'src', 'tests/support'], cwd=root)
with tarfile.open(fileobj=io.BytesIO(archive)) as tree:
    tree.extractall(baseline, filter='data')
versions = {'0.8.0-dev': baseline / 'src', '0.9.0-dev': root / 'src'}
commands = {}
executables = {}
for version, source in versions.items():
    exe = out / ('pipeline-' + version)
    common = [str(source / name) for name in ['raw_startup.cpp', 'logger.cpp', 'device_manager.cpp',
              'raw_buffer.cpp', 'cursor_fix.cpp', 'dpi_awareness.cpp', 'sensitivity_fix.cpp']]
    cmd = ['g++', '-DMIF_HOST_TESTING=1', '-std=c++17', '-O3', '-Wall', '-Wextra', '-Wpedantic',
           '-Werror', '-pthread', '-I' + str(source), '-I' + str(root / 'tests/support'),
           '-DMIF_RAW_SOURCE_PATH="' + str(source / 'raw_input.cpp') + '"',
           str(root / 'tests/benchmarks/pipeline_benchmark.cpp'),
           str(root / 'tests/support/windows_sync.cpp'), *common, '-o', str(exe)]
    result = subprocess.run(cmd, cwd=root, capture_output=True, text=True)
    (out / (version + '-build.log')).write_text(result.stdout + result.stderr)
    result.check_returncode()
    commands[version] = cmd
    executables[version] = exe
rows = []
orders = []
rng = random.Random(900)
for iteration in range(args.rounds):
    order = list(versions)
    rng.shuffle(order)
    orders.append(order)
    for version in order:
        result = subprocess.run([str(executables[version])], cwd=root, text=True, capture_output=True, timeout=180)
        result.check_returncode()
        (out / f'round-{iteration + 1}-{version}.csv').write_text(result.stdout)
        current = list(csv.DictReader(result.stdout.splitlines()))
        if len(current) != 14 or any(row['integrity'] != 'PASS' for row in current):
            raise RuntimeError('incomplete benchmark or input conservation failure')
        rows.extend({'round': iteration + 1, 'version': version, **row} for row in current)
    print(f'PASS: interleaved round {iteration + 1}', flush=True)
metrics = ['mean_ns_per_report', 'median_ns_per_report', 'p95_sample_ns_per_report',
           'p99_sample_ns_per_report', 'cpu_ns_per_report', 'throughput_reports_per_second']
summary = []
for path in ['capture_accumulate', 'queued_fake_win32']:
    for rate in [125, 250, 500, 1000, 2000, 4000, 8000]:
        row = {'path': path, 'workload_reports': rate}
        for version in versions:
            matching = [r for r in rows if r['version'] == version and r['path'] == path and int(r['rate']) == rate]
            for metric in metrics:
                row[version + '_' + metric] = statistics.median(float(r[metric]) for r in matching)
        before = row['0.8.0-dev_mean_ns_per_report']
        after = row['0.9.0-dev_mean_ns_per_report']
        row['change_ns_per_report'] = after - before
        row['change_percent'] = (after / before - 1) * 100
        summary.append(row)
for name, data in [('all-results.csv', rows), ('comparison.csv', summary)]:
    with (out / name).open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(data[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(data)
scope = {
    'scope': __doc__, 'baseline_commit': baseline_commit, 'environment': platform.platform(),
    'compiler': subprocess.check_output(['g++', '--version'], text=True).splitlines()[0],
    'rounds': args.rounds, 'orders': orders, 'commands': commands,
    'source_sha256': {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
                      for p in sorted((root / 'src').glob('*')) if p.is_file()},
    'percentiles': 'median across rounds of burst-average host cost, not individual event latency',
    'measured': ['host processing wall time', 'host CPU time', 'throughput', 'count integrity'],
    'not_evaluated': ['hardware polling', 'Windows SRW/API cost', 'native contention', 'allocations',
                      'OS queue residence', 'mouse-to-photon', 'game camera response'],
}
(out / 'scope.json').write_text(json.dumps(scope, indent=2) + '\n')
print('Results:', out)
