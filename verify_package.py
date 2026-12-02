from pathlib import Path
import hashlib
r=Path(__file__).resolve().parent
n=0
for line in (r/'SHA256SUMS').read_text().splitlines():
 h,name=line.split('  ',1);p=(r/name).resolve()
 assert r in p.parents and p.is_file() and hashlib.sha256(p.read_bytes()).hexdigest()==h,name
 n+=1
print('PASS:',n,'packaged hashes')
