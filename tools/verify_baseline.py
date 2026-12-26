#!/usr/bin/env python3
"""Check every ZIP member and every protected production/build file byte for byte."""
import argparse
import hashlib
import json
import pathlib
import zipfile
parser=argparse.ArgumentParser()
parser.add_argument('--strict-working-tree',action='store_true',help='Also require original runtime bytes (Phase 0 only)')
args=parser.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]
m=json.loads((root/'baseline/manifest.json').read_text())
archive=root/'baseline/upstream-v1.0.7.zip'
def require(condition, message):
    if not condition:
        raise SystemExit(message)

require(hashlib.sha256(archive.read_bytes()).hexdigest()==m['archive_sha256'], 'archive changed')
with zipfile.ZipFile(archive) as z:
    require(z.comment.decode()==m['archive_comment_commit'], 'archive commit comment changed')
    members={i.filename.split('/',1)[1]:i for i in z.infolist() if not i.is_dir()}
    require(members and set(members)==set(m['files']), 'archive inventory changed')
    for name,expected in m['files'].items():
        require(hashlib.sha256(z.read(members[name])).hexdigest()==expected, name+' archived bytes changed')
        if name.startswith('vendor/') or name in ('LICENSE','HighPollingRateFix.sln') or (args.strict_working_tree and name.startswith('src/')):
            require(hashlib.sha256((root/name).read_bytes()).hexdigest()==expected, name+' production changed')
print(f"PASS: {len(members)} original ZIP members verified; vendor/license/solution unchanged")
if args.strict_working_tree: print("PASS: current runtime also matches original bytes")
else: print("P1 source changes are intentional; review their Git diff and tests separately")
