#!/usr/bin/env python3
"""Package the verified development tree, regenerate manifests and verify every ZIP member."""
import pathlib,hashlib,json,zipfile,sys,re
from verify_pe import inspect
r=pathlib.Path(__file__).resolve().parents[1]
version=re.search(r'#define PLUGIN_VERSION "([^"]+)"',(r/'src/version.h').read_text())[1]
release_version=[int(x) for x in version.split('-')[0].split('.')]+[0]
target=pathlib.Path(sys.argv[1]).resolve() if len(sys.argv)>1 else r.parent/f'ModernInputFix-{version}-Release-x86.zip'
if target.is_relative_to(r):raise SystemExit('Output ZIP must be outside the source tree')
excluded={'.git','build','__pycache__'}
def files():
 return sorted(p for p in r.rglob('*') if p.is_file() and not any(x in excluded for x in p.relative_to(r).parts) and p.suffix!='.pyc')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
provenance=json.loads((r/'BUILD_PROVENANCE.json').read_text())
assert provenance['version']==version
for field,p in [('release',r/'ModernInputFix.asi'),('debug',r/'debug/ModernInputFix.asi')]:
 if not p.is_file() or not provenance.get(field,{}).get('sha256'):
  raise SystemExit(f'{field}: prepare the new ASI and its measured BUILD_PROVENANCE.json hash first; CI packages use cmake --install')
 report=inspect(p.read_bytes())
 assert report['file_version']==release_version and report['sha256']==provenance[field]['sha256'],f'{field}: artifact/provenance mismatch'
 assert version.encode('utf-16le') in p.read_bytes(),f'{field}: version string resource mismatch'
source=[]
for p in files():
 rel=p.relative_to(r)
 if rel.parts[0] in {'src','tests','tools','cmake','vendor','.github'} or str(rel) in {'CMakeLists.txt','ModernInputFix.ini','ModernInputFix.testing.ini','LICENSE'}:
  source.append({'path':rel.as_posix(),'sha256':sha(p),'bytes':p.stat().st_size})
manifest=r/('validation/'+version.split('-')[0]+'/source-manifest.json')
manifest.parent.mkdir(parents=True,exist_ok=True)
manifest.write_text(json.dumps({'version':version,'scope':'Source/configuration/build/test/vendor files; complete package integrity is in SHA256SUMS','files':source},indent=2)+'\n')
provenance['source_tree_manifest_sha256']=sha(manifest)
(r/'BUILD_PROVENANCE.json').write_text(json.dumps(provenance,indent=2)+'\n')
checksums=''.join(f'{sha(p)}  {p.relative_to(r).as_posix()}\n' for p in files() if p.name!='SHA256SUMS')
(r/'SHA256SUMS').write_text(checksums)
root=target.stem
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for p in files():
  info=zipfile.ZipInfo.from_file(p,root+'/'+p.relative_to(r).as_posix())
  info.compress_type=zipfile.ZIP_DEFLATED
  info.external_attr=(0o100755 if p.suffix=='.sh' else 0o100644)<<16
  z.writestr(info,p.read_bytes())
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for line in checksums.splitlines():
  digest,name=line.split('  ',1)
  assert hashlib.sha256(z.read(root+'/'+name)).hexdigest()==digest,name
 for name in ['ModernInputFix.asi','debug/ModernInputFix.asi']:
  assert inspect(z.read(root+'/'+name))['file_version']==release_version
 count=len(z.namelist())
digest=sha(target)
target.with_suffix(target.suffix+'.sha256').write_text(digest+'  '+target.name+'\n')
print(json.dumps({'archive':str(target),'files':count,'bytes':target.stat().st_size,'sha256':digest,'verified':'ZIP CRC, every member SHA-256 and both x86 PE/version resources'},indent=2))
