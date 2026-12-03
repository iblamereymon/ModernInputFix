#!/usr/bin/env python3
"""Publish bounded CI annotations; full raw evidence remains in uploaded artifacts."""
import argparse
import csv
import hashlib
import json
from pathlib import Path


def emit(title, data):
    value = json.dumps(data, ensure_ascii=True, separators=(',', ':'))
    value = value.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')
    if len(value) > 3900:
        raise RuntimeError('evidence annotation exceeds safe platform limit: ' + title)
    print('::notice title=' + title + '::' + value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--section', choices=('0.8.0-dev', '0.9.0-dev', '0.10.0-dev', 'metadata'), required=True)
    parser.add_argument('--folder', type=Path, default=Path('build/benchmark010/cl-native-clock-locks'))
    args = parser.parse_args()
    if args.section != 'metadata':
        rows = [r for r in csv.DictReader((args.folder / 'summary.csv').open()) if r['version'] == args.section]
        if len(rows) != 42:
            raise RuntimeError('expected all 42 comparative workloads')
        # Actions retains at most 10 notice annotations per step and truncates
        # long messages at 4096 characters. Nine bounded chunks fit both limits.
        for offset in range(0, len(rows), 5):
            emit('Pipeline benchmark ' + args.section + ' part ' + str(offset), rows[offset:offset+5])
        return
    scope = json.loads((args.folder / 'scope.json').read_text())
    if scope['status'] != 'complete':
        raise RuntimeError('benchmark incomplete')
    camera = json.loads(Path('build/010/camera-comparison/summary.json').read_text())
    if camera['status'] != 'PASS':
        raise RuntimeError('native camera cost comparison incomplete')
    keys = ('version', 'source_commit', 'median_us', 'p95_us', 'p99_us', 'max_us', 'qpc_hz')
    emit('Camera cost comparison', {key: camera[key] for key in ('status', 'configuration', 'method')} |
         {'results': [{key: row[key] for key in keys} for row in camera['results']]})
    emit('Clock benchmark', list(csv.DictReader((args.folder / 'clock-summary.csv').open())))
    emit('Benchmark provenance', {key: scope[key] for key in ('compiler_identity', 'environment', 'processor',
         'platform_mode', 'optimization_flags', 'rounds', 'samples_per_workload', 'adverse_metric_comparisons')} |
         {'source_fingerprints': {version: {key: row[key] for key in ('commit', 'tree_fingerprint_sha256')}
                                  for version, row in scope['versions'].items()}})
    files = sorted([*args.folder.glob('*.csv'), args.folder / 'scope.json'])
    hashes = [{'name': p.name, 'sha256': hashlib.sha256(p.read_bytes()).hexdigest()} for p in files]
    # 37 CSV/JSON files currently produce 4 hash notices + 3 metadata notices.
    if len(hashes) > 70:
        raise RuntimeError('split metadata into additional steps before exceeding annotation count')
    for offset in range(0, len(hashes), 10):
        emit('Benchmark file hashes ' + str(offset), hashes[offset:offset+10])


if __name__ == '__main__':
    main()
