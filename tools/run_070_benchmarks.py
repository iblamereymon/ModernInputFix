#!/usr/bin/env python3
"""Equivalent source workloads; synthetic host calls, not Windows or mouse-to-photon latency."""
import pathlib,subprocess,json,platform,csv,zipfile
r=pathlib.Path(__file__).resolve().parents[1];out=r/'build/benchmark070';out.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(r/'baseline/upstream-v1.0.7.zip') as z:z.extractall(out/'upstream')
up=next((out/'upstream').rglob('raw_input.cpp')).parent
cases=[('upstream-1.0.7',up,['-DMIF_UPSTREAM=1']),('0.4.0',r/'validation/0.7.0/baseline040/src',[]),('0.5.0',r/'validation/baseline050/src',[]),('0.6.0',r/'validation/0.7.0/baseline060/src',[]),('0.7.0',r/'validation/0.8.0/baseline070',['-DMIF_CURRENT_STATS=1'])]
commands={};executables=[]
fixture=(r/'tests/benchmarks/pipeline_benchmark.cpp').read_text().replace('125u,500u','125u,250u,500u')
(out/'pipeline070.cpp').write_text(fixture)
for name,src,defines in cases:
 exe=out/('pipeline-'+name)
 common=[] if name.startswith('upstream') else [str(src/n) for n in ['raw_startup.cpp','logger.cpp','device_manager.cpp','raw_buffer.cpp','cursor_fix.cpp','dpi_awareness.cpp','sensitivity_fix.cpp']]
 cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O3','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-I'+str(src),'-I'+str(r/'tests/support'),'-DMIF_RAW_SOURCE_PATH="'+str(src/'raw_input.cpp')+'"',*defines,str(out/'pipeline070.cpp'),str(r/'tests/support/windows_sync.cpp'),*common,'-o',str(exe)]
 commands[name]=cmd;b=subprocess.run(cmd,cwd=r,capture_output=True,text=True);(out/(name+'-build.log')).write_text(b.stdout+b.stderr);b.check_returncode();executables.append((name,exe))
for name,exe in executables:
 t=subprocess.run([str(exe)],capture_output=True,text=True,timeout=120);(out/(name+'.csv')).write_text(t.stdout);(out/(name+'-timings.log')).write_text(t.stderr);t.check_returncode();print(name,'PASS',flush=True)
old=list(csv.DictReader((out/'0.6.0.csv').open()));new=list(csv.DictReader((out/'0.7.0.csv').open()))
with (out/'comparison.csv').open('w') as f:
 w=csv.writer(f);w.writerow(['path','rate','old_ns','new_ns','time_reduction_percent','old_data_calls','new_data_calls','old_buffer_calls','new_buffer_calls','old_message_calls','new_message_calls'])
 for b,n in zip(old,new):
  assert (b['path'],b['rate'])==(n['path'],n['rate']);w.writerow([n['path'],n['rate'],b['mean_ns_per_report'],n['mean_ns_per_report'],round(100*(1-float(n['mean_ns_per_report'])/float(b['mean_ns_per_report'])),2),b['individual_api_calls'],n['individual_api_calls'],b['buffered_api_calls'],n['buffered_api_calls'],b['message_loop_calls'],n['message_loop_calls']])
(out/'scope.json').write_text(json.dumps({'scope':__doc__,'os':platform.platform(),'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'versions':[c[0] for c in cases],'samples':101,'virtual_rates':[125,250,500,1000,2000,4000,8000],'method':'Unpaced capture source and queued FIFO Win32 API doubles. P95/P99 are percentiles of burst-average ns/report. Sequential version runs; shared-host noise remains. CPU is host process CPU. Instrumented 0.7 age histograms separate from timed campaign.','not_measured':['native Win32 QPC/SRW/API overhead','native thread idle CPU/context switches','ETW','hardware polling/sensor latency','GTA camera runtime','mouse-to-photon','game FPS'],'commands':commands},indent=2)+'\n')

# Separate MRU workload: one repeatedly active physical device after populating 1/8/64 slots.
for name,src,_ in cases:
 if name not in ('0.6.0','0.7.0'):continue
 exe=out/('device-'+name)
 cmd=['g++','-std=c++17','-O3','-Wall','-Wextra','-Werror','-I'+str(src),str(r/'tests/benchmarks/device_cache_benchmark.cpp'),str(src/'device_manager.cpp'),'-o',str(exe)]
 subprocess.run(cmd,check=True)
 t=subprocess.run([str(exe)],capture_output=True,text=True,check=True);(out/('device-'+name+'.csv')).write_text(t.stdout)
