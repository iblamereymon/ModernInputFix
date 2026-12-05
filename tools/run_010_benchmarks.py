#!/usr/bin/env python3
"""Same-fixture/toolchain 0.8/0.9/0.10 unpaced source benchmarks; not hardware or game latency."""
import argparse
import csv
import datetime
import hashlib
import io
import json
import math
import os
import pathlib
import platform
import random
import shutil
import statistics
import subprocess
import sys
import tarfile

BASELINES = {
    '0.8.0-dev': '5dd35a3faa0512925393dd3cfaec9e317e02b187',
    '0.9.0-dev': '822db4219dfc39c76b745c80c234d8d22ef21e5d',
}
RATES = (125, 250, 500, 1000, 2000, 4000, 8000)
PROFILES = ('capture_default', 'capture_diagnostics', 'capture_four_consumers_notifications',
            'queued_individual_default', 'queued_buffered_low_latency', 'queued_buffered_diagnostics')
METRICS = ('mean_ns_per_report', 'median_ns_per_report', 'p95_sample_ns_per_report',
           'p99_sample_ns_per_report', 'cpu_ns_per_report', 'throughput_reports_per_second')


def fingerprint(folder):
    return {p.relative_to(folder).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(folder.rglob('*')) if p.is_file()}


def write_csv(path, rows):
    if not rows:
        raise RuntimeError('refusing to write an empty results table: ' + str(path))
    with path.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def checked_rows(output, samples):
    rows = list(csv.DictReader(output.splitlines()))
    expected = {(profile, rate) for profile in PROFILES for rate in RATES}
    actual = [(row.get('path'), int(row.get('rate', '-1'))) for row in rows]
    if len(rows) != len(expected) or set(actual) != expected:
        raise RuntimeError('benchmark CSV has missing, duplicate or unknown workloads')
    for row in rows:
        rate = int(row['rate'])
        consumers = 4 if 'four_consumers' in row['path'] else 1
        if row['integrity'] != 'PASS' or int(row['samples']) != samples or int(row['reports']) != rate * samples:
            raise RuntimeError('sample count or input conservation failed: ' + repr(row))
        if (int(row['sum_x']) != 3 * rate * samples * consumers or
                int(row['sum_y']) != -7 * rate * samples * consumers or
                int(row['sum_wheel']) != ((rate + 17) // 20) * 120 * samples * consumers or
                int(row['consumer_snapshots']) != samples * consumers):
            raise RuntimeError('independent consumer count conservation failed: ' + repr(row))
        if 'notifications' in row['path'] and int(row['notification_calls']) != samples * consumers:
            raise RuntimeError('notification integrity failed: ' + repr(row))
        for metric in METRICS:
            value = float(row[metric])
            if not math.isfinite(value) or value < 0 or (metric != 'cpu_ns_per_report' and value == 0):
                raise RuntimeError('invalid metric ' + metric + ': ' + repr(row))
        if not (float(row['min_ns_per_report']) <= float(row['median_ns_per_report']) <=
                float(row['p95_sample_ns_per_report']) <= float(row['p99_sample_ns_per_report']) <=
                float(row['max_ns_per_report'])):
            raise RuntimeError('inconsistent percentile ordering: ' + repr(row))
    return rows


def checked_raw_samples(rows, summaries, samples, clock=False):
    paths = ('timestamp_only', 'nonzero_duration') if clock else PROFILES
    expected = {(path, None) for path in paths} if clock else {(path, rate) for path in paths for rate in RATES}
    groups = {}
    for row in rows:
        key = (row['path'], None if clock else int(row['rate']))
        groups.setdefault(key, []).append(row)
    if set(groups) != expected:
        raise RuntimeError('raw sample CSV has unexpected or missing workloads')
    for key, observations in groups.items():
        first_index = 0 if clock else 1
        if len(observations) != samples or {int(row['sample']) for row in observations} != set(range(first_index, first_index + samples)):
            raise RuntimeError('raw sample CSV is incomplete or contains duplicate indices: ' + repr(key))
        costs = []
        for row in observations:
            count = int(row['iterations'] if clock else row['reports'])
            duration = float(row['total_ns'] if clock else row['wall_ns'])
            cost = float(row['ns_per_operation'] if clock else row['ns_per_report'])
            if count != (10000 if clock else key[1]) or not math.isfinite(cost) or not math.isfinite(duration) or cost <= 0 or duration <= 0 or abs(cost * count - duration) > 1:
                raise RuntimeError('raw sample CSV has invalid duration or count: ' + repr(row))
            costs.append(cost)
        summary = next(row for row in summaries if row['path'] == key[0] and (clock or int(row['rate']) == key[1]))
        mean = float(summary['mean_ns_per_operation'] if clock else summary['mean_ns_per_report'])
        if abs(statistics.mean(costs) - mean) > 0.002:
            raise RuntimeError('raw sample mean disagrees with summary: ' + repr(key))
    return rows


def checked_clock_rows(output, samples):
    rows = list(csv.DictReader(output.splitlines()))
    if len(rows) != 2 or {row.get('path') for row in rows} != {'timestamp_only', 'nonzero_duration'}:
        raise RuntimeError('clock CSV is missing a path or duplicates a path')
    for row in rows:
        if row['integrity'] != 'PASS' or int(row['samples']) != samples or int(row['iterations']) != 10000 or int(row['checksum']) <= 0:
            raise RuntimeError('clock integrity failed: ' + repr(row))
        for metric in ('mean_ns_per_operation', 'p50_ns_per_operation', 'p95_ns_per_operation', 'p99_ns_per_operation'):
            if not math.isfinite(float(row[metric])) or float(row[metric]) <= 0:
                raise RuntimeError('invalid clock timing: ' + repr(row))
    return rows


def native_sync_shim(support):
    # Rename only the synchronization double definitions. The test-only SRWLOCK
    # and CONDITION_VARIABLE are single, null-initialized pointer fields: Win32 ABI.
    # All other window/message/device/event functions remain explicit doubles.
    names = ('AcquireSRWLockExclusive', 'ReleaseSRWLockExclusive',
             'SleepConditionVariableSRW', 'WakeAllConditionVariable')
    prefix = '\n'.join('#define ' + name + ' MifDouble' + name for name in names)
    suffix = '\n'.join('#undef ' + name for name in names)
    return prefix + '\n#include "' + (support / 'windows_sync.cpp').as_posix() + '"\n' + suffix + r'''
namespace benchmark_native {
extern "C" __declspec(dllimport) void __stdcall AcquireSRWLockExclusive(void*);
extern "C" __declspec(dllimport) void __stdcall ReleaseSRWLockExclusive(void*);
extern "C" __declspec(dllimport) int __stdcall SleepConditionVariableSRW(void*,void*,unsigned long,unsigned long);
extern "C" __declspec(dllimport) void __stdcall WakeAllConditionVariable(void*);
extern "C" __declspec(dllimport) unsigned long __stdcall GetLastError();
}
static_assert(sizeof(void*)==4,"native source benchmark requires x86");
static_assert(sizeof(SRWLOCK)==sizeof(void*) && alignof(SRWLOCK)==alignof(void*),"SRW ABI mismatch");
static_assert(sizeof(CONDITION_VARIABLE)==sizeof(void*),"condition variable ABI mismatch");
void AcquireSRWLockExclusive(SRWLOCK* value){benchmark_native::AcquireSRWLockExclusive(value);}
void ReleaseSRWLockExclusive(SRWLOCK* value){benchmark_native::ReleaseSRWLockExclusive(value);}
BOOL SleepConditionVariableSRW(CONDITION_VARIABLE* cv,SRWLOCK* lock,DWORD ms,ULONG flags){const auto result=benchmark_native::SleepConditionVariableSRW(cv,lock,ms,flags);if(!result)fake::lastError=static_cast<DWORD>(benchmark_native::GetLastError());return result;}
void WakeAllConditionVariable(CONDITION_VARIABLE* value){benchmark_native::WakeAllConditionVariable(value);}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', choices=('cl', 'g++'), default='cl' if os.name == 'nt' else 'g++')
    parser.add_argument('--platform', choices=('source-doubles', 'native-clock-locks'))
    parser.add_argument('--rounds', type=int, default=5)
    parser.add_argument('--samples', type=int, default=101)
    parser.add_argument('--build-dir', type=pathlib.Path)
    parser.add_argument('--build-only', action='store_true', help='compile identical frozen sources; do not measure')
    parser.add_argument('--timeout', type=int, default=240)
    args = parser.parse_args()
    if args.rounds < 3:
        parser.error('at least three interleaved rounds are required')
    if not 3 <= args.samples <= 10001:
        parser.error('--samples must be in [3, 10001]')
    if args.timeout < 1:
        parser.error('--timeout must be positive')
    mode = args.platform or ('native-clock-locks' if args.compiler == 'cl' else 'source-doubles')
    if mode == 'native-clock-locks' and (args.compiler != 'cl' or os.name != 'nt'):
        parser.error('native-clock-locks requires native Windows MSVC x86; use source-doubles for host checks')
    root = pathlib.Path(__file__).resolve().parents[1]
    version_header = (root / 'src/version.h').read_text(encoding='utf-8')
    if '#define PLUGIN_VERSION "0.10.0-dev"' not in version_header.splitlines():
        parser.error('This historical benchmark requires the 0.10.0-dev checkout. '
                     'Use run_feature_completion_benchmarks.py for the 0.11 comparison.')
    out = (args.build_dir or root / 'build' / 'benchmark010' / (args.compiler.replace('+', 'p') + '-' + mode)).resolve()
    out.mkdir(parents=True, exist_ok=True)
    for pattern in ('all-*.csv', 'summary.csv', 'clock-summary.csv', 'comparison.csv', 'round-*-samples.csv', 'round-*-clock-samples.csv'):
        for stale in out.glob(pattern):
            stale.unlink()
    scope = {
        'runner_sha256': hashlib.sha256(pathlib.Path(__file__).read_bytes()).hexdigest(),
        'scheduling': 'unaffinitized process on a shared host; no CPU frequency/power or background-load control',
        'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'scope': __doc__, 'status': 'preparing', 'compiler_family': args.compiler, 'platform_mode': mode,
        'environment': platform.platform(), 'host_machine': platform.machine(),
        'processor': platform.processor() or os.environ.get('PROCESSOR_IDENTIFIER', 'not reported'),
        'rounds': args.rounds, 'samples_per_workload': args.samples,
        'warmup': 'three full bursts per workload before timed samples, plus one discarded executable run per version',
        'seed': 1000, 'orders': [], 'commands': {}, 'processes': [],
        'versions': {}, 'fixture_sha256': {}, 'support_sha256': {},
        'cpu_clock': 'GetProcessTimes kernel+user (100 ns units; OS accounting resolution applies)' if os.name == 'nt' else 'std::clock process CPU (CLOCKS_PER_SEC units)',
        'cpu_scope': 'whole repeated workload including resets, synthetic queue preparation and conservation checks; excludes warmup and CSV writes',
        'wall_scope': 'capture plus all consumer Take calls and conservation checks; queued profiles also include RawInputThread entry/window/timer setup through doubles on every burst; excludes queue preparation and reset',
        'clock_boundary': 'real Windows QPC via isolated Win32 ABI imports' if os.name == 'nt' else 'steady_clock QPC boundary double',
        'clock_microbenchmark_boundary': 'real Windows headers/QPC' if args.compiler == 'cl' else 'deterministic QPC boundary double; arithmetic only',
        'synchronization': 'real Windows SRW/CV via isolated Win32 ABI imports' if mode == 'native-clock-locks' else 'std::mutex/condition_variable SRW/CV doubles',
        'remaining_boundaries': 'window/message queue/raw input/device/focus/event notifications are test doubles, including native-clock-locks mode',
        'pacing': 'unpaced bursts; rate is reports per burst, not measured hardware Hz',
        'raw_sample_indices': 'pipeline1..N; clock0..N-1',
        'percentiles': 'nearest-rank P50/P95/P99 of burst-average ns/report; summary medians across rounds; never event latency',
        'comparison': 'same executable fixture/support, compiler and flags for each immutable source snapshot; never mix toolchains or modes',
        'not_measured': ['hardware polling', 'physical input latency', 'native OS queue residence',
                         'native notification cost', 'native contended capture/consumer scheduling',
                         'idle wakeups/context switches', 'allocations', 'mouse-to-photon', 'FPS', 'game camera response'],
    }

    def save_scope():
        (out / 'scope.json').write_text(json.dumps(scope, indent=2) + '\n', encoding='utf-8')

    def run(command, label, cwd=out, allow_failure=False):
        stdout_path, stderr_path = out / (label + '.stdout.log'), out / (label + '.stderr.log')
        entry = {'command': list(map(str, command)), 'cwd': str(cwd),
                 'stdout': str(stdout_path), 'stderr': str(stderr_path)}
        try:
            result = subprocess.run(command, cwd=cwd, text=True, capture_output=True, timeout=args.timeout)
            stdout, stderr, code = result.stdout, result.stderr, result.returncode
        except subprocess.TimeoutExpired as error:
            def decoded(value):
                return value.decode(errors='replace') if isinstance(value, bytes) else (value or '')
            stdout, stderr, code = decoded(error.stdout), decoded(error.stderr) + '\nTIMEOUT: ' + str(error), -1
        except OSError as error:
            stdout, stderr, code = '', str(error), -1
        stdout_path.write_text(stdout, encoding='utf-8')
        stderr_path.write_text(stderr, encoding='utf-8')
        entry['exit_code'] = code
        scope['processes'].append(entry)
        save_scope()
        if code and not allow_failure:
            raise RuntimeError(f'{label} failed (exit {code}); command: {command!r}\n'
                               f'logs: {stdout_path} {stderr_path}\n{stdout[-6000:]}{stderr[-6000:]}')
        return stdout, stderr

    try:
        save_scope()
        if not shutil.which(args.compiler):
            raise RuntimeError(f'{args.compiler} not found; MSVC requires an x86 Developer Command Prompt')
        compiler_out = run([args.compiler, '--version'] if args.compiler == 'g++' else ['cl'], 'compiler', allow_failure=True)
        scope['compiler_identity'] = ''.join(compiler_out).strip()
        # Freeze all inputs before compiling; the fingerprint describes exactly
        # the bytes used even when other work continues in the checkout.
        fixtures = out / 'fixture'
        fixtures.mkdir(exist_ok=True)
        fixture = fixtures / 'pipeline_benchmark.cpp'
        shutil.copy2(root / 'tests/benchmarks/pipeline_benchmark.cpp', fixture)
        clock_fixture = fixtures / 'clock_benchmark.cpp'
        shutil.copy2(root / 'tests/benchmarks/clock_benchmark.cpp', clock_fixture)
        support = fixtures / 'support'
        if support.exists():
            shutil.rmtree(support)
        shutil.copytree(root / 'tests/support', support)
        scope['fixture_sha256'] = fingerprint(fixtures)
        scope['support_sha256'] = fingerprint(support)
        sources = {}
        for version, commit in {**BASELINES, '0.10.0-dev': None}.items():
            snapshot = out / 'snapshots' / version
            if snapshot.exists():
                shutil.rmtree(snapshot)
            snapshot.mkdir(parents=True)
            if commit:
                # Both exact historical commits must exist locally. Do not fetch
                # or silently substitute HEAD; CI checkout needs fetch-depth: 0.
                try:
                    archive = subprocess.check_output(['git', 'archive', commit, 'src'], cwd=root, stderr=subprocess.PIPE)
                except subprocess.CalledProcessError as error:
                    raise RuntimeError(f'cannot archive fixed {version} commit {commit}; ensure git history exists '
                                       '(CI actions/checkout fetch-depth: 0).\n' + error.stderr.decode(errors='replace')) from error
                with tarfile.open(fileobj=io.BytesIO(archive)) as tree:
                    members = tree.getmembers()
                    for member in members:
                        path = pathlib.PurePosixPath(member.name)
                        if path.is_absolute() or '..' in path.parts or not (member.isfile() or member.isdir()):
                            raise RuntimeError('unsafe source archive entry: ' + member.name)
                    for member in members:
                        target = snapshot / member.name
                        if member.isdir():
                            target.mkdir(parents=True, exist_ok=True)
                        else:
                            target.parent.mkdir(parents=True, exist_ok=True)
                            with tree.extractfile(member) as archived, target.open('wb') as stream:
                                shutil.copyfileobj(archived, stream)
            else:
                shutil.copytree(root / 'src', snapshot / 'src')
            source = snapshot / 'src'
            sources[version] = source
            hashes = fingerprint(source)
            scope['versions'][version] = {'commit': commit, 'source_sha256': hashes,
                'tree_fingerprint_sha256': hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()}
        scope['current_checkout_head'] = run(['git', 'rev-parse', 'HEAD'], 'checkout-head', cwd=root)[0].strip()
        scope['current_checkout_status'] = run(['git', 'status', '--porcelain'], 'checkout-status', cwd=root)[0]
        sync = support / 'windows_sync.cpp'
        if mode == 'native-clock-locks':
            sync = fixtures / 'native_sync.cpp'
            sync.write_text(native_sync_shim(support), encoding='utf-8')
        scope['fixture_sha256'] = fingerprint(fixtures)
        executables, clock_executables = {}, {}
        for version, source in sources.items():
            folder = out / ('build-' + version)
            folder.mkdir(exist_ok=True)
            exe = folder / ('pipeline.exe' if args.compiler == 'cl' else 'pipeline')
            common = [source / name for name in ('raw_startup.cpp', 'logger.cpp', 'device_manager.cpp',
                      'raw_buffer.cpp', 'cursor_fix.cpp', 'dpi_awareness.cpp', 'sensitivity_fix.cpp', 'clock.cpp')]
            raw_define = 'MIF_RAW_SOURCE_PATH="' + (source / 'raw_input.cpp').as_posix() + '"'
            if args.compiler == 'cl':
                flags = ['/nologo', '/std:c++17', '/EHsc', '/O2', '/MT', '/W4', '/WX']
                command = ['cl', *flags, '/DMIF_HOST_TESTING=1', '/DMIF_BENCH_010=1', '/D' + raw_define,
                           '/I' + str(source), '/I' + str(support), str(fixture), str(sync), *map(str, common),
                           '/Fe:' + str(exe), '/Fo:' + str(folder) + os.sep, '/link', '/MACHINE:X86', 'kernel32.lib']
            else:
                flags = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-pthread']
                command = ['g++', *flags, '-DMIF_HOST_TESTING=1', '-DMIF_BENCH_010=1', '-D' + raw_define,
                           '-I' + str(source), '-I' + str(support), str(fixture), str(sync), *map(str, common), '-o', str(exe)]
            scope['optimization_flags'] = flags
            scope['commands'][version] = command
            run(command, version + '-build', cwd=folder)
            executables[version] = exe
            clock_exe = folder / ('clock.exe' if args.compiler == 'cl' else 'clock')
            if args.compiler == 'cl':
                clock_command = ['cl', *flags, '/I' + str(source), str(clock_fixture), str(source / 'clock.cpp'),
                                 '/Fe:' + str(clock_exe), '/Fo:' + str(folder) + os.sep, '/link', '/MACHINE:X86', 'kernel32.lib']
            else:
                clock_command = ['g++', *flags, '-DMIF_HOST_TESTING=1', '-I' + str(source), '-I' + str(support),
                                 str(clock_fixture), str(source / 'clock.cpp'), '-o', str(clock_exe)]
            scope['commands'][version + '-clock'] = clock_command
            run(clock_command, version + '-clock-build', cwd=folder)
            clock_executables[version] = clock_exe
            print('BUILT:', version, flush=True)
        if args.build_only:
            scope['status'] = 'build-only; no measurements'
            save_scope()
            print('Build evidence:', out)
            return 0
        for version, exe in executables.items():
            checked_rows(run([str(exe), str(args.samples)], 'warmup-' + version)[0], args.samples)
            checked_clock_rows(run([str(clock_executables[version]), '--samples', str(args.samples)], 'warmup-clock-' + version)[0], args.samples)
        all_rows, all_samples, clock_rows, clock_samples = [], [], [], []
        rng = random.Random(scope['seed'])
        for iteration in range(args.rounds):
            order = list(executables)
            rng.shuffle(order)
            scope['orders'].append(order)
            for version in order:
                label = f'round-{iteration + 1}-{version}'
                raw_file = out / (label + '-samples.csv')
                stdout, _ = run([str(executables[version]), str(args.samples), str(raw_file)], label)
                current = checked_rows(stdout, args.samples)
                all_rows.extend({'round': iteration + 1, 'version': version, **row} for row in current)
                raw_rows = list(csv.DictReader(raw_file.read_text(encoding='utf-8').splitlines()))
                checked_raw_samples(raw_rows, current, args.samples)
                all_samples.extend({'round': iteration + 1, 'version': version, **row} for row in raw_rows)
                write_csv(out / 'all-results.csv', all_rows)
                write_csv(out / 'all-samples.csv', all_samples)
                clock_raw_file = out / (label + '-clock-samples.csv')
                clock_stdout, _ = run([str(clock_executables[version]), '--samples', str(args.samples),
                                       '--raw-csv', str(clock_raw_file)], label + '-clock')
                current_clock = checked_clock_rows(clock_stdout, args.samples)
                clock_rows.extend({'round': iteration + 1, 'version': version, **row} for row in current_clock)
                current_clock_samples = checked_raw_samples(list(csv.DictReader(clock_raw_file.read_text(encoding='utf-8').splitlines())), current_clock, args.samples, clock=True)
                clock_samples.extend({'round': iteration + 1, 'version': version, **row} for row in current_clock_samples)
                write_csv(out / 'all-clock-results.csv', clock_rows)
                write_csv(out / 'all-clock-samples.csv', clock_samples)
            print(f'PASS: interleaved round {iteration + 1}', flush=True)
        summary, comparisons = [], []
        for profile in PROFILES:
            for rate in RATES:
                medians = {}
                for version in sources:
                    rows = [r for r in all_rows if r['version'] == version and r['path'] == profile and int(r['rate']) == rate]
                    values = {metric: statistics.median(float(r[metric]) for r in rows) for metric in METRICS}
                    medians[version] = values
                    summary.append({'version': version, 'path': profile, 'reports_per_burst': rate, 'rounds': len(rows),
                        **values, 'round_mean_min': min(float(r['mean_ns_per_report']) for r in rows),
                        'round_mean_max': max(float(r['mean_ns_per_report']) for r in rows)})
                for baseline in BASELINES:
                    for metric in METRICS:
                        before, after = medians[baseline][metric], medians['0.10.0-dev'][metric]
                        percent = (after / before - 1) * 100 if before else None
                        favorable = after > before if metric == 'throughput_reports_per_second' else after < before
                        below_cpu_resolution = metric == 'cpu_ns_per_report' and (before == 0 or after == 0)
                        comparisons.append({'baseline': baseline, 'current': '0.10.0-dev', 'path': profile,
                            'reports_per_burst': rate, 'metric': metric, 'before': before, 'after': after,
                            'change': after - before, 'change_percent': percent,
                            'direction': 'inconclusive' if below_cpu_resolution else 'unchanged' if after == before else 'favorable' if favorable else 'adverse',
                            'qualification': 'below process CPU accounting resolution' if below_cpu_resolution else 'descriptive synthetic result; no significance or hardware gain inferred'})
        write_csv(out / 'summary.csv', summary)
        clock_summary = []
        clock_metrics = ('mean_ns_per_operation', 'p50_ns_per_operation', 'p95_ns_per_operation', 'p99_ns_per_operation')
        for path in ('timestamp_only', 'nonzero_duration'):
            values = {}
            for version in sources:
                matching = [row for row in clock_rows if row['version'] == version and row['path'] == path]
                values[version] = {metric: statistics.median(float(row[metric]) for row in matching) for metric in clock_metrics}
                clock_summary.append({'version': version, 'path': path, 'rounds': len(matching), **values[version]})
            for baseline in BASELINES:
                for metric in clock_metrics:
                    before, after = values[baseline][metric], values['0.10.0-dev'][metric]
                    comparisons.append({'baseline': baseline, 'current': '0.10.0-dev', 'path': 'clock_' + path,
                        'reports_per_burst': 'not applicable', 'metric': metric, 'before': before, 'after': after,
                        'change': after - before, 'change_percent': (after / before - 1) * 100,
                        'direction': 'unchanged' if after == before else 'favorable' if after < before else 'adverse',
                        'qualification': 'native QPC microbenchmark' if args.compiler == 'cl' else 'arithmetic with deterministic QPC double; no native QPC gain inferred'})
        write_csv(out / 'clock-summary.csv', clock_summary)
        write_csv(out / 'comparison.csv', comparisons)
        scope['status'] = 'complete'
        scope['adverse_metric_comparisons'] = sum(row['direction'] == 'adverse' for row in comparisons)
        print('Results:', out)
        print('Adverse metric comparisons (all retained):', scope['adverse_metric_comparisons'])
        return 0
    except Exception as error:
        scope['status'] = 'failed'
        scope['failure'] = str(error)
        print('ERROR:', error, file=sys.stderr, flush=True)
        return 1
    finally:
        save_scope()


if __name__ == '__main__':
    sys.exit(main())
