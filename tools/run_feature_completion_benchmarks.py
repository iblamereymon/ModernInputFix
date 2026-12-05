#!/usr/bin/env python3
"""Before/after synthetic software benchmark for ModernInputFix 0.10 and 0.11.

The default campaign uses Windows MSVC Release x86. --host-smoke checks the
fixtures and evidence schema on Linux with g++ and modeled OS boundaries.
"""
import argparse
from collections import defaultdict
import csv
from datetime import datetime, timezone
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import platform
import random
import re
import shutil
import statistics
import subprocess
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[1]
BASELINE = '371d4e9184c4f2d8c7553a9d300251542466639e'
RATES = (125, 250, 500, 1000, 2000, 4000, 8000)
PROFILES = ('off', 'on', 'latency_only', 'open_failed')
PATHS = ('event', 'individual_burst', 'buffered_burst')
WORKLOADS = ([(path, profile, 1) for path in PATHS for profile in PROFILES] +
             [('contended', profile, consumers) for consumers in (1, 4, 8) for profile in ('off', 'on')])
CAMERA_SAMPLES = {'camera_unchanged': 1001, 'camera_retirement': 1, 'camera_handover': 1}
RAW_FIELDS = ('reports', 'sample', 'ticks', 'qpc_hz', 'x', 'y', 'wheel', 'horizontal_wheel',
              'consumer_reads', 'empty_reads', 'notifications', 'individual_calls', 'buffer_calls', 'controls')
CAMERA_FIELDS = ('path', 'sample', 'ticks', 'qpc_hz')
MSVC_FLAGS = ['/nologo', '/std:c++17', '/EHsc', '/O2', '/MT', '/DNDEBUG', '/W4', '/WX']
HOST_FLAGS = ['-std=c++17', '-O2', '-DNDEBUG', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-pthread']
RAW_SOURCES = ('raw_startup.cpp', 'logger.cpp', 'device_manager.cpp', 'raw_buffer.cpp',
               'cursor_fix.cpp', 'dpi_awareness.cpp', 'sensitivity_fix.cpp', 'clock.cpp')
FIXTURE_FILES = (
    'tests/benchmarks/feature_completion_boundary.h',
    'tests/benchmarks/feature_completion_camera_benchmark.cpp',
    'tests/benchmarks/feature_completion_logger.cpp',
    'tests/benchmarks/feature_completion_native_boundary.cpp',
    'tests/benchmarks/feature_completion_raw_benchmark.cpp',
    'tests/benchmarks/feature_completion_sync.cpp',
    'tests/integration/windows_camera_fixture.h',
    'tests/unit/camera_010_fixtures.h',
    'tests/support/windows.h',
    'tests/support/windows_sync.cpp',
    'tests/support/thread_crt_stub.h',
    'tests/support/diagnostics_boundary/windows.h',
)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fingerprint(folder):
    return {path.relative_to(folder).as_posix(): sha256(path)
            for path in sorted(folder.rglob('*')) if path.is_file()}


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, allow_nan=False) + '\n', encoding='utf-8')


def write_csv(path, rows):
    if not rows:
        raise ValueError(f'empty table {path.name}')
    with path.open('w', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def read_table(output, expected_fields):
    reader = csv.DictReader(io.StringIO(output), strict=True)
    if tuple(reader.fieldnames or ()) != expected_fields:
        raise ValueError(f'invalid CSV header: {reader.fieldnames!r}')
    rows = []
    for entry in reader:
        if tuple(entry) != expected_fields or any(value is None for value in entry.values()):
            raise ValueError(f'incomplete or extra sample fields: {entry!r}')
        rows.append({key: value if key == 'path' else int(value) for key, value in entry.items()})
    return rows


def verify_raw(stdout, stderr, workload, samples, version):
    path, profile, consumers = workload
    raw = read_table(stdout, RAW_FIELDS)
    expected_indices = {(rate, number) for rate in RATES for number in range(1, samples + 1)}
    actual_indices = [(row['reports'], row['sample']) for row in raw]
    if len(actual_indices) != len(expected_indices) or set(actual_indices) != expected_indices:
        raise ValueError('raw samples missing, duplicated or unknown')
    if len({row['qpc_hz'] for row in raw}) != 1:
        raise ValueError('inconsistent QPC frequency')

    for row in raw:
        rate = row['reports']
        x_odd = rate // 2
        y_positive = (rate + 2) // 3
        expected = (consumers * (3 * (rate - x_odd) - 5 * x_odd),
                    consumers * (11 * y_positive - 7 * (rate - y_positive)),
                    -consumers * 120 * ((rate + 17) // 20),
                    consumers * 120 * ((rate + 16) // 20))
        if tuple(row[key] for key in ('x', 'y', 'wheel', 'horizontal_wheel')) != expected:
            raise ValueError(f'raw conservation failed: {row!r}')
        if row['ticks'] <= 0 or row['qpc_hz'] <= 0 or row['notifications'] != consumers * (rate if path == 'event' else 1):
            raise ValueError(f'invalid duration or notifications: {row!r}')
        if path == 'contended':
            if row['empty_reads'] < consumers or row['consumer_reads'] - row['empty_reads'] < 2 * consumers:
                raise ValueError(f'concurrent readers did not progress: {row!r}')
        elif row['empty_reads'] != 1 or row['consumer_reads'] != (rate + 1 if path == 'event' else 2):
            raise ValueError(f'invalid consumer read count: {row!r}')
        if path == 'buffered_burst':
            if not (0 < row['individual_calls'] <= rate and row['buffer_calls'] > 0):
                raise ValueError(f'buffered loop was not exercised: {row!r}')
        elif row['individual_calls'] != rate or row['buffer_calls'] != 0:
            raise ValueError(f'individual acquisition conservation failed: {row!r}')
        if row['controls'] != int(path.endswith('_burst')):
            raise ValueError(f'queue control failed to progress: {row!r}')

    lines = list(csv.reader(io.StringIO(stderr), strict=True))
    if len(lines) != len(RATES) + 1 or len(lines[0]) != 6 or lines[0][0] != 'diagnostics':
        raise ValueError('missing or malformed diagnostic evidence')
    opens, writes, writer, histograms, counters = map(int, lines[0][1:])
    expected_writer = profile == 'on' or profile == 'latency_only' and version == 'candidate'
    expected_hist = (profile != 'off') if version == 'baseline' else expected_writer
    expected_counters = profile == 'on' or profile == 'open_failed' and version == 'baseline'
    if ((opens, writes > 0, writer, histograms, counters) !=
            (int(expected_writer or profile == 'open_failed'), expected_writer,
             int(expected_writer), int(expected_hist), int(expected_counters))) or writes < 0:
        raise ValueError('diagnostics activation differs from declared source policy')
    diagnostic = {}
    for line in lines[1:]:
        if len(line) != 8 or line[0] != 'workload':
            raise ValueError(f'invalid diagnostics evidence: {line!r}')
        rate, cpu, processing, oldest, decode, burst, input_reports = map(int, line[1:])
        if rate not in RATES or rate in diagnostic or min(cpu, processing, oldest, decode, burst, input_reports) < 0:
            raise ValueError(f'invalid diagnostics workload: {line!r}')
        if processing != (rate * samples if expected_hist else 0) or input_reports != (rate * samples if expected_counters else 0):
            raise ValueError(f'capture diagnostics count mismatch: {line!r}')
        if (expected_hist and oldest < samples * consumers) or (not expected_hist and oldest != 0):
            raise ValueError(f'age diagnostics count mismatch: {line!r}')
        if (bool(decode) != (expected_hist and path == 'buffered_burst') or
                bool(burst) != (expected_hist and path.endswith('_burst'))):
            raise ValueError(f'queue diagnostics count mismatch: {line!r}')
        diagnostic[rate] = {'reports': rate, 'cpu_total_ns': cpu, 'capture_histograms': processing,
                            'oldest_age_histograms': oldest, 'decode_histograms': decode, 'burst_histograms': burst,
                            'input_statistics_reports': input_reports, 'file_open_calls': opens,
                            'bootstrap_write_calls': writes, 'scheduled_writer_calls': writer}
    return raw, list(diagnostic.values())


def verify_camera(stdout):
    rows = read_table(stdout, CAMERA_FIELDS)
    expected = {(path, index) for path, samples in CAMERA_SAMPLES.items() for index in range(1, samples + 1)}
    if len(rows) != len(expected) or {(r['path'], r['sample']) for r in rows} != expected:
        raise ValueError('camera samples missing, duplicated or unknown')
    if any(row['ticks'] <= 0 or row['qpc_hz'] <= 0 for row in rows) or len({r['qpc_hz'] for r in rows}) != 1:
        raise ValueError('invalid camera QPC observations')
    return rows


def workload_key(row):
    return row['path'], row['profile'], row['consumers'], row['reports']


def measurement_ticks(row):
    return row['ticks'] * 1e9 / row['qpc_hz']


def sample_metrics(rows, operations, cpu):
    time = sorted(measurement_ticks(row) / operations for row in rows)
    mean = statistics.fmean(time)
    percentile = lambda percent: time[(len(time) * percent + 99) // 100 - 1]
    return {
        'mean_ns_per_operation': mean,
        'p50_ns_per_operation': percentile(50),
        'p95_ns_per_operation': percentile(95) if len(time) > 1 else 'NA',
        'p99_ns_per_operation': percentile(99) if len(time) > 1 else 'NA',
        'min_ns_per_operation': time[0],
        'max_ns_per_operation': time[-1],
        'throughput_operations_per_second': 1e9 / mean,
        'cpu_ns_per_operation': cpu / (len(rows) * operations) if cpu else 'NA',
    }


def summaries(raw, diagnostic, camera):
    groups = defaultdict(list)
    diagnostic_groups = {(r['version'], r['round'], *workload_key(r)): r for r in diagnostic}
    for row in raw:
        groups[(row['version'], row['round'], *workload_key(row))].append(row)
    for row in camera:
        groups[(row['version'], row['round'], row['path'], 'off', 'NA', 'NA')].append(row)

    rounds = []
    by_version = defaultdict(list)
    for group, rows in sorted(groups.items()):
        version, round_number, path, profile, consumers, reports = group
        diagnostic_row = diagnostic_groups.get(group, {})
        metrics = sample_metrics(rows, 1 if reports == 'NA' else reports, diagnostic_row.get('cpu_total_ns'))
        keys = {'path': path, 'profile': profile, 'consumers': consumers, 'reports': reports}
        rounds.append({'version': version, 'round': round_number, **keys, 'samples': len(rows), **metrics})
        by_version[(version, path, profile, consumers, reports)].append(metrics)

    summary = []
    medians = defaultdict(dict)
    for (version, path, profile, consumers, reports), values in sorted(by_version.items()):
        metrics = {}
        for metric in values[0]:
            observed = [row[metric] for row in values if row[metric] != 'NA']
            metrics[metric] = statistics.median(observed) if len(observed) == len(values) else 'NA'
        medians[path, profile, consumers, reports][version] = metrics
        summary.append({'version': version, 'path': path, 'profile': profile, 'consumers': consumers,
                        'reports': reports, 'rounds': len(values), **metrics,
                        'round_mean_min_ns': min(row['mean_ns_per_operation'] for row in values),
                        'round_mean_max_ns': max(row['mean_ns_per_operation'] for row in values)})

    comparison = []
    for (path, profile, consumers, reports), versions in sorted(medians.items()):
        for metric, before in versions['baseline'].items():
            after = versions['candidate'][metric]
            available = before != 'NA' and after != 'NA'
            throughput = metric == 'throughput_operations_per_second'
            adverse = (after < before if throughput else after > before) if available else False
            comparison.append({
                'path': path, 'profile': profile, 'consumers': consumers, 'reports': reports, 'metric': metric,
                'before': before, 'after': after, 'delta': after - before if available else 'NA',
                'delta_percent': 100 * (after / before - 1) if available and before else 'NA',
                'direction': ('adverse' if adverse else 'unchanged' if before == after else 'favorable') if available else 'NA',
                'basis': 'source_policy_changed' if profile in ('open_failed', 'latency_only') else 'equivalent_requests',
            })
    return rounds, summary, comparison


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT)


def unpack_source(commit, destination):
    archive = git('archive', commit, 'src', 'vendor/minhook')
    with tarfile.open(fileobj=io.BytesIO(archive)) as tree:
        for member in tree:
            path = PurePosixPath(member.name)
            if path.is_absolute() or '..' in path.parts or not (member.isfile() or member.isdir()):
                raise ValueError(f'unexpected git archive member: {member.name}')
            target = destination / member.name
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with tree.extractfile(member) as source, target.open('wb') as stream:
                    shutil.copyfileobj(source, stream)


class Campaign:
    def __init__(self, args, output):
        self.args = args
        self.output = output
        self.logs = output / 'logs'
        self.logs.mkdir()
        self.fixture = output / 'fixture'
        self.native = not args.host_smoke
        self.flags = MSVC_FLAGS if self.native else HOST_FLAGS
        self.compiler = shutil.which('cl.exe' if self.native else 'g++')
        self.scope = {
            'schema': 1, 'status': 'preparing', 'started_utc': datetime.now(timezone.utc).isoformat(),
            'mode': 'msvc-release-x86' if self.native else 'host-smoke',
            'native_comparison': self.native, 'compiler': self.compiler, 'flags': self.flags,
            'runner_sha256': sha256(Path(__file__)),
            'environment': {'platform': platform.platform(), 'machine': platform.machine(),
                            'logical_cpus': os.cpu_count(), 'processor': os.getenv('PROCESSOR_IDENTIFIER') or platform.processor(),
                            'runner_os': os.getenv('RUNNER_OS'), 'image_os': os.getenv('ImageOS'),
                            'image_version': os.getenv('ImageVersion'), 'github_run': os.getenv('GITHUB_RUN_ID'),
                            'github_sha': os.getenv('GITHUB_SHA')},
            'source': {}, 'processes': [], 'orders': [], 'executables': {},
            'rounds': args.rounds, 'samples_per_raw_workload': args.samples, 'seed': 11371,
            'raw_warmup': 'three full validated bursts per workload before timing',
            'camera_warmup': 'twenty unchanged updates before 1001 QPC intervals, then one retirement and one handover per round',
            'clock': 'native QPC' if self.native else 'steady_clock boundary',
            'synchronization': 'native SRW/CV and event handles for production slots' if self.native else 'mutex/CV and modeled events',
            'cpu_scope': ('GetProcessTimes kernel + user' if self.native else 'std::clock process CPU') +
                         ' around each repeated raw workload including resets and conservation checks; zero resolves to NA',
            'wall_scope': 'raw packet publication, Take, movement checks, notification waits; queued and concurrent workloads include fixture scheduling',
            'diagnostics_scope': ('one immutable profile per process, real per-tree StartDiagnostics and sink bootstrap; '
                                  'file calls modeled and scheduled writer parked; legacy latency-only and open-failed policy differs'),
            'raw_scope': ('unpaced synthetic reports; modeled Win32 window/focus/Raw Input API queue/device; '
                          'one coalesced notification per burst/consumer or per report in the event lane; '
                          'contended reads are cued every 32 publications while the producer proceeds, with a mid-burst progress checkpoint and synchronized final notification'),
            'fixture_settings': 'one immutable profile; error logging, stuck-button repair, and cursor clipping disabled in raw lanes',
            'camera_scope': 'private mapped x86 instructions and formal pointer/coverage checks; real Win32 memory/protection APIs',
            'comparisons': ('nearest-rank burst-average ns/operation percentiles per round; medians across rounds; '
                            'one camera retirement and handover observation per round, with per-round tail percentiles NA'),
            'variance': 'shared VM scheduling without fixed affinity, power control, or background-load isolation',
            'na': ['native ETW/stage attribution', 'allocations', 'hardware polling', 'physical input latency',
                   'physical queue residence', 'mouse-to-photon', 'camera CPU', 'game timing', 'FPS'],
        }

    def save(self):
        write_json(self.output / 'scope.json', self.scope)

    def run(self, command, label, cwd, check=True):
        command = list(map(str, command))
        output_path, error_path = self.logs / (label + '.stdout.log'), self.logs / (label + '.stderr.log')
        entry = {'command': command, 'cwd': str(cwd), 'stdout': output_path.name, 'stderr': error_path.name}
        try:
            result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, errors='replace', timeout=self.args.timeout)
            out, error, code = result.stdout, result.stderr, result.returncode
        except subprocess.TimeoutExpired as exc:
            out = (exc.stdout or b'').decode(errors='replace')
            error = (exc.stderr or b'').decode(errors='replace') + f'\nTIMEOUT: {exc}\n'
            code = -1
        except OSError as exc:
            out, error, code = '', str(exc), -1
        output_path.write_text(out, encoding='utf-8')
        error_path.write_text(error, encoding='utf-8')
        self.scope['processes'].append({**entry, 'exit_code': code})
        if code and check:
            raise RuntimeError(f'{label} failed ({code}), see {output_path} and {error_path}\n{out[-3000:]}\n{error[-3000:]}')
        return out, error

    def snapshot(self, label, commit):
        folder = self.output / 'snapshots' / label
        if commit:
            unpack_source(commit, folder)
        else:
            shutil.copytree(ROOT / 'src', folder / 'src')
        files = fingerprint(folder)
        version = re.search(r'^#define PLUGIN_VERSION "([^"]+)"$', (folder / 'src/version.h').read_text(),
                            flags=re.MULTILINE)
        if not version:
            raise ValueError(f'missing plugin version in {folder}')
        expected_version = '0.10.0-dev' if label == 'baseline' else '0.11.0-dev'
        if (label == 'baseline' or self.native) and version.group(1) != expected_version:
            raise ValueError(f'{label} version {version.group(1)} does not match {expected_version}')
        self.scope['source'][label] = {
            'commit': commit, 'plugin_version': version.group(1), 'file_sha256': files,
            'tree_sha256': hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest(),
        }
        return folder

    def build(self, label, snapshot):
        src = snapshot / 'src'
        tests = self.fixture / 'tests'
        support = tests / 'support'
        bench = tests / 'benchmarks'
        folder = self.output / 'executables' / label
        folder.mkdir(parents=True)
        raw = folder / ('raw.exe' if self.native else 'raw')
        raw_sources = [bench / ('feature_completion_' + name + '.cpp') for name in ('raw_benchmark', 'logger', 'sync')]
        raw_sources += [src / name for name in RAW_SOURCES]
        definitions = ['MIF_HOST_TESTING=1', f'MIF_RAW_SOURCE_PATH="{(src / "raw_input.cpp").as_posix()}"',
                       f'MIF_BENCH_LOGGER_SOURCE="{(src / "logger_windows.cpp").as_posix()}"']
        if label == 'baseline':
            definitions.append('MIF_BENCH_BASELINE=1')
        if self.native:
            kernel = folder / 'native-boundary.obj'
            self.run([self.compiler, *self.flags, '/D_WIN32_WINNT=0x0601', '/c', str(bench / 'feature_completion_native_boundary.cpp'),
                      '/Fo:' + str(kernel)], label + '-native-boundary', folder)
            self.run([self.compiler, *self.flags, '/DMIF_BENCH_NATIVE=1', *('/D' + item for item in definitions),
                      '/I' + str(support / 'diagnostics_boundary'), '/I' + str(support), '/I' + str(src),
                      *raw_sources, kernel, '/Fe:' + str(raw), '/Fo:' + str(folder) + os.sep,
                      '/link', '/MACHINE:X86', 'kernel32.lib'], label + '-raw-build', folder)
        else:
            self.run([self.compiler, *self.flags, *('-D' + item for item in definitions),
                      '-I' + str(support / 'diagnostics_boundary'), '-I' + str(support), '-I' + str(src),
                      *raw_sources, '-o', raw], label + '-raw-build', folder)
        self.scope['executables'][label] = {'raw_sha256': sha256(raw)}
        camera = None
        if self.native:
            camera_folder = folder / 'camera'
            camera_folder.mkdir()
            camera = camera_folder / 'camera.exe'
            hde = camera_folder / 'hde32.obj'
            self.run([self.compiler, '/nologo', '/c', '/W3', '/MT', '/O2', '/DNDEBUG',
                      snapshot / 'vendor/minhook/src/hde/hde32.c', '/Fo:' + str(hde)],
                     label + '-hde-build', camera_folder)
            self.run([self.compiler, *self.flags, '/D_WIN32_WINNT=0x0601', '/I' + str(src),
                      bench / 'feature_completion_camera_benchmark.cpp', src / 'sensitivity_fix.cpp',
                      src / 'thread_freeze.cpp', src / 'logger.cpp', hde, '/Fe:' + str(camera),
                      '/link', '/MACHINE:X86', '/BASE:0x10000000', '/DYNAMICBASE:NO'],
                     label + '-camera-build', camera_folder)
            self.scope['executables'][label]['camera_sha256'] = sha256(camera)
        print(f'BUILT {label}', flush=True)
        return raw, camera

    def execute(self):
        if not self.compiler:
            raise RuntimeError('compiler unavailable; native runs require the MSVC x86 Developer Command Prompt')
        compiler_probe = [self.compiler] if self.native else [self.compiler, '--version']
        self.scope['compiler_identity'] = '\n'.join(self.run(compiler_probe, 'compiler', self.output, check=False)).strip()
        self.scope['current_head'] = git('rev-parse', 'HEAD').decode().strip()
        self.scope['checkout_status'] = git('status', '--porcelain').decode()
        for name in FIXTURE_FILES:
            target = self.fixture / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, target)
        self.scope['fixtures_sha256'] = fingerprint(self.fixture)
        candidate = None if self.args.host_smoke else git('rev-parse', '--verify', 'HEAD^{commit}').decode().strip()
        snapshots = {'baseline': self.snapshot('baseline', BASELINE), 'candidate': self.snapshot('candidate', candidate)}
        executables = {label: self.build(label, source) for label, source in snapshots.items()}
        self.save()
        if self.args.build_only:
            self.scope['status'] = 'build-only'
            return

        raw, diagnostics, camera = [], [], []
        randomizer = random.Random(self.scope['seed'])
        workloads = WORKLOADS + ([('camera', 'off', 'NA')] if self.native else [])
        for number in range(1, self.args.rounds + 1):
            jobs = list(enumerate(workloads))
            randomizer.shuffle(jobs)
            for index, (path, profile, consumers) in jobs:
                order = ('baseline', 'candidate') if (index + number) % 2 else ('candidate', 'baseline')
                self.scope['orders'].append({'round': number, 'path': path, 'profile': profile,
                                             'consumers': consumers, 'order': order})
                for label in order:
                    name = f'{number:02d}-{label}-{path}-{profile}-{consumers}'
                    identity = {'version': label, 'round': number}
                    raw_exe, camera_exe = executables[label]
                    if path == 'camera':
                        stdout, _ = self.run([camera_exe], name, self.output)
                        camera.extend({**identity, **row} for row in verify_camera(stdout))
                    else:
                        stdout, stderr = self.run([raw_exe, path, profile, consumers, self.args.samples], name, self.output)
                        samples, state = verify_raw(stdout, stderr, (path, profile, consumers), self.args.samples, label)
                        keys = {**identity, 'path': path, 'profile': profile, 'consumers': consumers}
                        raw.extend({**keys, **row} for row in samples)
                        diagnostics.extend({**keys, **row} for row in state)
            # Keep completed round evidence even if a subsequent process fails.
            write_csv(self.output / 'raw-samples.csv', raw)
            write_csv(self.output / 'raw-diagnostics-cpu.csv', diagnostics)
            if self.native:
                write_csv(self.output / 'camera-samples.csv', camera)
            self.save()
            print(f'PASS interleaved round {number}', flush=True)

        rounds, summary, comparison = summaries(raw, diagnostics, camera)
        write_csv(self.output / 'round-results.csv', rounds)
        write_csv(self.output / 'summary.csv', summary)
        write_csv(self.output / 'comparison.csv', comparison)
        self.scope['adverse_comparisons'] = sum(row['direction'] == 'adverse' for row in comparison)
        self.scope['status'] = 'complete'
        if not self.native:
            self.scope['camera_status'] = 'NA: Windows fixture and native APIs unavailable in host smoke'

    def seal(self):
        self.scope['finished_utc'] = datetime.now(timezone.utc).isoformat()
        self.save()
        evidence = [self.output / 'scope.json', *self.output.glob('*.csv'), *self.logs.glob('*.log')]
        write_json(self.output / 'evidence-sha256.json', {
            path.relative_to(self.output).as_posix(): sha256(path) for path in sorted(evidence)
        })


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host-smoke', action='store_true', help='Build the candidate worktree with g++ and run modeled boundaries')
    parser.add_argument('--build-dir', type=Path)
    parser.add_argument('--build-only', action='store_true')
    parser.add_argument('--rounds', type=int, default=5)
    parser.add_argument('--samples', type=int)
    parser.add_argument('--timeout', type=int, default=180, help='per executable/compiler deadline in seconds')
    args = parser.parse_args()
    if args.samples is None:
        args.samples = 3 if args.host_smoke else 101
    if args.rounds < 3 or not 3 <= args.samples <= 10001 or args.timeout < 1:
        parser.error('require at least three rounds, 3–10001 samples and a positive timeout')
    if not args.host_smoke and os.name != 'nt':
        parser.error('Windows MSVC x86 is required; use --host-smoke for fixture/schema validation')
    default = ROOT / 'build/feature-completion/bench' / ('host-smoke' if args.host_smoke else 'native')
    output = (args.build_dir or default).resolve()
    if output.exists() and (not output.is_dir() or any(output.iterdir())):
        parser.error(f'use an empty evidence directory; existing results are preserved at {output}')
    output.mkdir(parents=True, exist_ok=True)
    campaign = Campaign(args, output)
    try:
        campaign.execute()
        print(f'Benchmark evidence: {output}', flush=True)
        return 0
    except (OSError, ValueError, RuntimeError, csv.Error, subprocess.CalledProcessError) as error:
        campaign.scope['status'] = 'failed'
        campaign.scope['failure'] = str(error)
        print(f'ERROR: {error}', file=sys.stderr, flush=True)
        return 1
    finally:
        campaign.seal()


if __name__ == '__main__':
    sys.exit(main())
