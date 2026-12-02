#!/usr/bin/env python3
"""One bounded three-version campaign; actual capture sources against host API doubles."""
import argparse,pathlib,subprocess,zipfile,json,platform,csv
p=argparse.ArgumentParser();p.add_argument('--baseline',type=pathlib.Path,required=True);a=p.parse_args()
r=pathlib.Path(__file__).resolve().parents[1];out=r/'build/benchmark060';out.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(r/'baseline/upstream-v1.0.7.zip') as z:z.extractall(out/'upstream')
up=next((out/'upstream').rglob('raw_input.cpp')).parent
cases=[('upstream-1.0.7',up,['-DMIF_UPSTREAM=1']),('0.5.0',a.baseline.resolve()/'src',[]),('0.6.0',r/'src',['-DMIF_CURRENT_STATS=1'])]
commands={}
executables=[]
for name,source,defines in cases:
 exe=out/('pipeline-'+name)
 common=[] if name.startswith('upstream') else [str(source/n) for n in ['raw_startup.cpp','logger.cpp','device_manager.cpp','raw_buffer.cpp','cursor_fix.cpp','dpi_awareness.cpp','sensitivity_fix.cpp']]
 command=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O3','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-I'+str(source),'-I'+str(r/'tests/support'),'-DMIF_RAW_SOURCE_PATH="'+str(source/'raw_input.cpp')+'"',*defines,str(r/'tests/benchmarks/pipeline_benchmark.cpp'),str(r/'tests/support/windows_sync.cpp'),*common,'-o',str(exe)]
 commands[name]=command
 b=subprocess.run(command,cwd=r,capture_output=True,text=True);(out/(name+'-build.log')).write_text(b.stdout+b.stderr);b.check_returncode()
 executables.append((name,exe))
for name,exe in executables:
 t=subprocess.run([str(exe)],capture_output=True,text=True,timeout=120);(out/(name+'.csv')).write_text(t.stdout);(out/(name+'-timings.log')).write_text(t.stderr);t.check_returncode()
 print(name,'PASS',flush=True)
old=list(csv.DictReader((out/'0.5.0.csv').open()));new=list(csv.DictReader((out/'0.6.0.csv').open()))
with (out/'comparison.csv').open('w') as f:
 w=csv.writer(f);w.writerow(['path','rate','old_ns','new_ns','time_reduction_percent','old_data_calls','new_data_calls','old_buffer_calls','new_buffer_calls','old_message_calls','new_message_calls'])
 for b,n in zip(old,new):
  assert (b['path'],b['rate'])==(n['path'],n['rate'])
  w.writerow([n['path'],n['rate'],b['mean_ns_per_report'],n['mean_ns_per_report'],round(100*(1-float(n['mean_ns_per_report'])/float(b['mean_ns_per_report'])),2),b['individual_api_calls'],n['individual_api_calls'],b['buffered_api_calls'],n['buffered_api_calls'],b['message_loop_calls'],n['message_loop_calls']])
(out/'scope.json').write_text(json.dumps({'campaigns':1,'versions':[c[0] for c in cases],'os':platform.platform(),'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'samples_per_workload':101,'virtual_rates':[125,500,1000,2000,4000,8000],'scope':'Unpaced host capture code and FIFO API doubles, single producer/consumer thread. Percentiles of per-burst average ns/report; not physical or native Windows input latency. Windows SRW/interlocked are host doubles. Queued API counts are modeled, not actual calls to Windows. Optional 0.6 timing pass is separate and instrumented.','not_measured':['native Windows CPU/idle','native SRW contention','physical sensor timestamps','mouse-to-photon','camera angular correctness'],'commands':commands},indent=2)+'\n')
