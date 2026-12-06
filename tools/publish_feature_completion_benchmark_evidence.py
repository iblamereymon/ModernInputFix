#!/usr/bin/env python3
"""Publish bounded GitHub Actions annotations after validating artifact hashes.

Each section is one JSON object compressed with zlib and base64 encoded. Join
the numbered data chunks, then base64-decode and zlib-decompress to recover it.
The artifact retains all raw rows and captured subprocess output.
"""
import argparse
import base64
import csv
import json
from pathlib import Path, PurePosixPath
import zlib

from run_feature_completion_benchmarks import BASELINE, sha256

SECTIONS = ('metadata', 'event', 'individual_burst', 'buffered_burst', 'contended', 'camera')
REQUIRED = {'scope.json', 'raw-samples.csv', 'raw-diagnostics-cpu.csv', 'camera-samples.csv',
            'round-results.csv', 'summary.csv', 'comparison.csv'}


def validate(folder):
    manifest_file = folder / 'evidence-sha256.json'
    manifest = json.loads(manifest_file.read_text(encoding='utf-8'))
    if not REQUIRED <= manifest.keys():
        raise ValueError('incomplete evidence manifest')
    for name, expected in manifest.items():
        path = PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts or sha256(folder / path) != expected:
            raise ValueError(f'evidence hash mismatch: {name}')
    scope = json.loads((folder / 'scope.json').read_text(encoding='utf-8'))
    if (scope['status'] != 'complete' or scope['mode'] != 'msvc-release-x86' or
            scope['source']['baseline']['commit'] != BASELINE or scope['samples_per_raw_workload'] < 101 or
            not scope['source']['candidate']['commit']):
        raise ValueError('expected complete Windows/MSVC x86 before/after campaign')
    return scope, manifest


def observations(folder, section):
    with (folder / 'summary.csv').open(encoding='utf-8', newline='') as stream:
        table = csv.DictReader(stream)
        rows = [list(row.values()) for row in table if row['path'] == section or
                section == 'camera' and row['path'].startswith('camera_')]
        columns = table.fieldnames
    if not rows:
        raise ValueError(f'missing summary rows for {section}')
    return {'columns': columns, 'summary_rows': rows}


def emit(section, payload):
    data = json.dumps(payload, ensure_ascii=True, separators=(',', ':'), allow_nan=False).encode()
    encoded = base64.b64encode(zlib.compress(data, 9)).decode('ascii')
    chunks = [encoded[i:i + 3750] for i in range(0, len(encoded), 3750)]
    if len(chunks) > 10:
        raise ValueError(f'{section} annotation requires too many chunks')
    for i, chunk in enumerate(chunks, 1):
        record = json.dumps({'i': i, 'total': len(chunks), 'data': chunk}, separators=(',', ':'))
        print(f'::notice title=Feature completion benchmark {section} {i} of {len(chunks)}::{record}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--folder', type=Path, default=Path('build/feature-completion/bench/native'))
    parser.add_argument('--section', choices=SECTIONS, required=True)
    args = parser.parse_args()
    scope, manifest = validate(args.folder)
    if args.section == 'metadata':
        keys = ('schema', 'mode', 'compiler_identity', 'flags', 'environment', 'rounds', 'samples_per_raw_workload',
                'seed', 'runner_sha256', 'raw_scope', 'diagnostics_scope', 'camera_scope', 'cpu_scope',
                'wall_scope', 'comparisons', 'variance', 'na', 'adverse_comparisons')
        payload = {key: scope[key] for key in keys}
        payload['sources'] = {version: {k: row[k] for k in ('commit', 'plugin_version', 'tree_sha256')}
                              for version, row in scope['source'].items()}
        payload['evidence_sha256'] = {name: manifest[name] for name in sorted(REQUIRED)}
        payload['manifest_sha256'] = sha256(args.folder / 'evidence-sha256.json')
    else:
        payload = observations(args.folder, args.section)
    emit(args.section, payload)


if __name__ == '__main__':
    main()
