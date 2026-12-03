#!/usr/bin/env python3
"""Same compiler/fixture for every source snapshot; randomized interleaved rounds; unpaced host workloads only."""
import argparse,pathlib,subprocess,json,platform,csv,zipfile,random,statistics
p=argparse.ArgumentParser();p.add_argument('--rounds',type=int,default=5);a=p.parse_args()
r=pathlib.Path(__file__).resolve().parents[1];out=r/'build/benchmark080';out.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(r/'baseline/upstream-v1.0.7.zip') as z:z.extractall(out/'upstream')
up=next((out/'upstream').rglob('raw_input.cpp')).parent
cases=[('upstream-1.0.7',up,['-DMIF_UPSTREAM=1']),('0.5.0',r/'validation/baseline050/src',[]),('0.6.0',r/'validation/0.7.0/baseline060/src',[]),('0.7.0',r/'validation/0.8.0/baseline070',[]),('0.8.0',r/'src',[])]
commands={};exe={}
for name,src,defines in cases:
 common=[] if name.startswith('upstream') else [str(src/n) for n in ['raw_startup.cpp','logger.cpp','device_manager.cpp','raw_buffer.cpp','cursor_fix.cpp','dpi_awareness.cpp','sensitivity_fix.cpp']]
 cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O3','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-I'+str(src),'-I'+str(r/'tests/support'),'-DMIF_RAW_SOURCE_PATH="'+str(src/'raw_input.cpp')+'"',*defines,str(r/'tests/benchmarks/pipeline_benchmark.cpp'),str(r/'tests/support/windows_sync.cpp'),*common,'-o',str(out/('pipeline-'+name))]
 commands[name]=cmd;t=subprocess.run(cmd,cwd=r,capture_output=True,text=True);(out/(name+'-build.log')).write_text(t.stdout+t.stderr);t.check_returncode();exe[name]=out/('pipeline-'+name)
 if name in ('0.6.0','0.7.0','0.8.0'):
  subprocess.run(['g++','-std=c++17','-O3','-Wall','-Wextra','-Werror','-I'+str(src),str(r/'tests/benchmarks/device_cache_benchmark.cpp'),str(src/'device_manager.cpp'),'-o',str(out/('device-'+name))],check=True)
# Repeatable randomized order, reversed on alternating rounds, never CPU pinned.
rng=random.Random(8080);orders=[];allrows=[];device=[]
for round_ in range(a.rounds):
 names=list(exe);rng.shuffle(names);orders.append(names)
 for name in names:
  t=subprocess.run([str(exe[name])],capture_output=True,text=True,timeout=120);t.check_returncode();(out/(f'round-{round_+1}-{name}.csv')).write_text(t.stdout)
  rows=list(csv.DictReader(t.stdout.splitlines()));assert len(rows)==14 and all(x['integrity']=='PASS' for x in rows)
  allrows.extend([{'round':round_+1,'version':name,**x} for x in rows])
  if name in ('0.6.0','0.7.0','0.8.0'):
   t=subprocess.run([str(out/('device-'+name))],capture_output=True,text=True,timeout=120);t.check_returncode();(out/(f'device-round-{round_+1}-{name}.csv')).write_text(t.stdout)
   device.extend([{'round':round_+1,'version':name,**x} for x in csv.DictReader(t.stdout.splitlines())])
 print('round',round_+1,'PASS',flush=True)
for filename,rows in [('all-results.csv',allrows),('all-device-results.csv',device)]:
 with (out/filename).open('w') as f:w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
summary=[]
for name,_,_ in cases:
 for path in ['capture_accumulate','queued_fake_win32']:
  for workload in [125,250,500,1000,2000,4000,8000]:
   rows=[x for x in allrows if x['version']==name and x['path']==path and int(x['rate'])==workload]
   summary.append({'version':name,'path':path,'workload':workload,'rounds':len(rows),**{k:statistics.median(float(x[k]) for x in rows) for k in ['mean_ns_per_report','median_ns_per_report','p95_sample_ns_per_report','p99_sample_ns_per_report','cpu_ns_per_report','throughput_reports_per_second']},'round_mean_min':min(float(x['mean_ns_per_report']) for x in rows),'round_mean_max':max(float(x['mean_ns_per_report']) for x in rows)})
with (out/'summary.csv').open('w') as f:w=csv.DictWriter(f,fieldnames=list(summary[0]));w.writeheader();w.writerows(summary)
(out/'scope.json').write_text(json.dumps({'scope':__doc__,'os':platform.platform(),'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'orders':orders,'rounds':a.rounds,'samples_per_workload_per_round':101,'warmup_reports_per_workload':1000,'commands':commands,'percentiles':'per-burst average cost, not per-report hardware latency','not_measured':['native Windows APIs/QPC/ETW','hardware polling and latency','mouse-to-photon','FPS','native GTA camera gain','idle wakeups or OS context switches']},indent=2)+'\n')
