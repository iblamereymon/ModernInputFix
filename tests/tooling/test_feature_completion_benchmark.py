#!/usr/bin/env python3
"""Checks that the benchmark rejects incomplete or corrupt evidence."""
from argparse import Namespace
import base64
from contextlib import redirect_stdout
import csv
import io
import json
import shutil
import subprocess
from pathlib import Path
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import publish_feature_completion_benchmark_evidence as publisher
import run_feature_completion_benchmarks as runner


def sample_data():
    raw = io.StringIO()
    writer = csv.writer(raw, lineterminator='\n')
    writer.writerow(runner.RAW_FIELDS)
    lines = ['diagnostics,1,1,1,1,1']
    for rate in runner.RATES:
        x = sum(-5 if index % 2 else 3 for index in range(rate))
        y = sum(-7 if index % 3 else 11 for index in range(rate))
        vertical = sum(-120 for index in range(rate) if index % 20 == 2)
        horizontal = sum(120 for index in range(rate) if index % 20 == 3)
        for i in range(1, 4):
            writer.writerow((rate, i, 100, 10000000, x, y, vertical, horizontal, rate + 1, 1, rate, rate, 0, 0))
        lines.append(f'workload,{rate},0,{rate * 3},{rate * 3},0,0,{rate * 3}')
    return raw.getvalue(), '\n'.join(lines)


class BenchmarkEvidence(unittest.TestCase):
    @unittest.skipUnless(shutil.which('g++'), 'host linker check requires g++')
    def test_parked_writer_links_without_dead_code_elimination(self):
        root=Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory() as temporary:
            folder=Path(temporary)
            main=folder/'main.cpp'
            main.write_text('''#include <windows.h>
#include "config.h"
#include "logger.h"
#include "feature_completion_boundary.h"
BOOL QueryPerformanceFrequency(LARGE_INTEGER*) { return FALSE; }
BOOL QueryPerformanceCounter(LARGE_INTEGER*) { return FALSE; }
int main() {
    mif::Settings s; s.logErrors=false; s.logLatencyStatistics=true;
    mif::PublishSettings(s);
    return mif::StartDiagnostics(L"unused",s) && benchmark::writerStarts==1 &&
        benchmark::writes && mif::EffectiveRuntimeDiagnostics().phase==mif::DiagnosticPhase::Running ? 0 : 1;
}
''')
            sources=['tests/benchmarks/feature_completion_logger.cpp','src/logger.cpp',
                     'src/clock.cpp','src/sensitivity_fix.cpp','tests/support/windows_sync.cpp']
            command=['g++','-std=c++17','-O0','-pthread','-DMIF_HOST_TESTING=1',
                '-DMIF_BENCH_LOGGER_SOURCE="'+str(root/'src/logger_windows.cpp')+'"',
                '-I'+str(root/'tests/support/diagnostics_boundary'),'-I'+str(root/'tests/support'),
                '-I'+str(root/'tests/benchmarks'),'-I'+str(root/'src'),str(main),
                *[str(root/s) for s in sources],'-o',str(folder/'link-check')]
            build=subprocess.run(command,capture_output=True,text=True,timeout=60)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            executed=subprocess.run([str(folder/'link-check')],capture_output=True,text=True,timeout=10)
            self.assertEqual(executed.returncode,0,executed.stdout+executed.stderr)

    def test_fixture_conservation_accepts_complete_samples(self):
        raw, diagnostics = sample_data()
        observations, rows = runner.verify_raw(raw, diagnostics, ('event', 'on', 1), 3, 'candidate')
        self.assertEqual(len(observations), 21)
        self.assertEqual(len(rows), 7)
        metrics = runner.sample_metrics(observations[:3], 125, rows[0]['cpu_total_ns'])
        self.assertEqual(metrics['cpu_ns_per_operation'], 'NA')
        self.assertEqual(metrics['p99_ns_per_operation'], 80)

    def test_fixture_rejects_missing_duplicate_and_malformed_samples(self):
        raw, diagnostics = sample_data()
        lines = raw.splitlines()
        damaged = (lines[:-1], lines[:-1] + lines[1:2], lines[:-1] + [lines[-1] + ',extra'])
        for rows in damaged:
            with self.assertRaises(ValueError):
                runner.verify_raw('\n'.join(rows), diagnostics, ('event', 'on', 1), 3, 'candidate')

    def test_fixture_rejects_corrupt_signed_counts_and_notifications(self):
        raw, diagnostics = sample_data()
        lines = raw.splitlines()
        for field in ('wheel', 'horizontal_wheel', 'notifications'):
            row = lines[-1].split(',')
            row[runner.RAW_FIELDS.index(field)] = '0'
            with self.assertRaises(ValueError):
                runner.verify_raw('\n'.join(lines[:-1] + [','.join(row)]), diagnostics, ('event', 'on', 1), 3, 'candidate')

    def test_fixture_rejects_claimed_active_profile_with_no_histograms(self):
        raw, diagnostics = sample_data()
        diagnostics = diagnostics.replace('workload,125,0,375,375', 'workload,125,0,0,0')
        with self.assertRaisesRegex(ValueError, 'diagnostics count mismatch'):
            runner.verify_raw(raw, diagnostics, ('event', 'on', 1), 3, 'candidate')

    def test_nonzero_and_timeout_preserve_failure_evidence(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            args = Namespace(host_smoke=True, rounds=3, samples=3, timeout=1)
            campaign = runner.Campaign(args, folder)
            for label, script, code in (('failure', 'raise SystemExit(3)', 3),
                                        ('timeout', 'import time; time.sleep(10)', -1)):
                with self.assertRaises(RuntimeError):
                    campaign.run([sys.executable, '-c', script], label, folder)
                self.assertEqual(campaign.scope['processes'][-1]['exit_code'], code)
            self.assertIn('TIMEOUT', (folder / 'logs/timeout.stderr.log').read_text())

    def test_publisher_bounded_roundtrip(self):
        payload = {'mean_ns_per_operation': 321, 'values': list(range(6000))}
        output = io.StringIO()
        with redirect_stdout(output):
            publisher.emit('event', payload)
        lines = output.getvalue().splitlines()
        self.assertLessEqual(len(lines), 10)
        self.assertTrue(all(len(line) < 4096 for line in lines))
        records = [json.loads(line.rsplit('::', 1)[-1]) for line in lines]
        self.assertEqual([record['i'] for record in records], list(range(1, len(records) + 1)))
        data = ''.join(record['data'] for record in records)
        self.assertEqual(json.loads(zlib.decompress(base64.b64decode(data))), payload)


if __name__ == '__main__':
    unittest.main()
