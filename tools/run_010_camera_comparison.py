#!/usr/bin/env python3
"""Descriptive native camera cache/revalidation cost, same Win32 lab across three pinned source trees."""
import io
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/010/camera-comparison'
VERSIONS = [('0.8.0-dev', '5dd35a3faa0512925393dd3cfaec9e317e02b187'),
            ('0.9.0-dev', '822db4219dfc39c76b745c80c234d8d22ef21e5d'), ('0.10.0-dev', None)]


def main():
    version_header = (ROOT / 'src/version.h').read_text(encoding='utf-8')
    if '#define PLUGIN_VERSION "0.10.0-dev"' not in version_header.splitlines():
        print('This historical camera comparison requires the 0.10.0-dev checkout. '
              'Use run_feature_completion_benchmarks.py for the 0.11 comparison.', file=sys.stderr)
        return 2
    if os.name != 'nt':
        print('NOT RUN: requires Windows/MSVC x86')
        return 2
    OUT.mkdir(parents=True, exist_ok=True)
    evidence = {'scope': __doc__, 'configuration': 'Release /O2 /MT x86',
                'method': 'one fresh process per version; 20 warmups and 1001 QPC intervals per process; descriptive, not multi-round significance',
                'limitations': 'private fixtures, no GTA dispatch; historical cache versus active validation; not physical latency',
                'status': 'pending', 'results': []}
    for version, commit in VERSIONS:
        source = ROOT
        folder = OUT / version
        folder.mkdir(exist_ok=True)
        if commit:
            source = folder / 'source'
            source.mkdir(exist_ok=True)
            archive = subprocess.check_output(['git', 'archive', commit, 'src', 'vendor'], cwd=ROOT)
            with tarfile.open(fileobj=io.BytesIO(archive)) as tree:
                for member in tree.getmembers():
                    parts = Path(member.name).parts
                    if member.name.startswith('/') or '..' in parts or not (member.isdir() or member.isfile()):
                        raise RuntimeError('unexpected archive member')
                    target = source / member.name
                    if member.isdir():
                        target.mkdir(parents=True, exist_ok=True)
                    else:
                        target.parent.mkdir(parents=True, exist_ok=True)
                        with tree.extractfile(member) as archived:
                            target.write_bytes(archived.read())
        command = [sys.executable, str(ROOT / 'tools/run_native_camera_smoke.py'), '--configuration', 'Release',
                   '--case', 'unchanged', '--source-root', str(source), '--build-dir', str(folder / 'lab')]
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=240)
        (folder / 'run.log').write_text(result.stdout + result.stderr, encoding='utf-8')
        print(result.stdout + result.stderr, end='', flush=True)
        values = re.search(r'median_us=([\d.]+) p95_us=([\d.]+) p99_us=([\d.]+) max_us=([\d.]+) qpc_hz=(\d+)', result.stdout)
        row = {'version': version, 'source_commit': commit or subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
               'exit_code': result.returncode, 'command': command}
        if values:
            row.update(dict(zip(('median_us', 'p95_us', 'p99_us', 'max_us', 'qpc_hz'), map(float, values.groups()))))
        evidence['results'].append(row)
        if result.returncode or not values:
            evidence['status'] = 'FAIL'
            (OUT / 'summary.json').write_text(json.dumps(evidence, indent=2) + '\n', encoding='utf-8')
            raise RuntimeError('native camera comparison failed: ' + version)
    evidence['status'] = 'PASS'
    (OUT / 'summary.json').write_text(json.dumps(evidence, indent=2) + '\n', encoding='utf-8')
    print('PASS: native camera cost comparison, descriptive only')
    return 0


if __name__ == '__main__':
    sys.exit(main())
