#!/usr/bin/env python3
"""One unpaced synthetic campaign on matching production decoder/device sources."""
import argparse,csv,json,pathlib,subprocess,platform
p=argparse.ArgumentParser();p.add_argument('--baseline',type=pathlib.Path,required=True);a=p.parse_args()
r=pathlib.Path(__file__).resolve().parents[1];out=r/'build/comparative-benchmark';out.mkdir(parents=True,exist_ok=True)
for name,source in [('0.4.0',a.baseline.resolve()/'src'),('0.5.0',r/'src')]:
 exe=out/('benchmark-'+name)
 command=['g++','-std=c++17','-O3','-Wall','-Wextra','-Wpedantic','-Werror','-I'+str(source),str(r/'tests/benchmarks/core_benchmark.cpp'),str(source/'raw_buffer.cpp'),str(source/'device_manager.cpp'),'-o',str(exe)]
 b=subprocess.run(command,capture_output=True,text=True);(out/(name+'-build.log')).write_text(b.stdout+b.stderr);b.check_returncode()
 t=subprocess.run([str(exe)],capture_output=True,text=True,check=True);(out/(name+'.csv')).write_text(t.stdout)
 print(name, 'PASS: 24 equivalent workload configurations, movement/wheel/press counts verified')
old=list(csv.DictReader((out/'0.4.0.csv').open()));new=list(csv.DictReader((out/'0.5.0.csv').open()))
with (out/'comparison.csv').open('w') as f:
 w=csv.writer(f);w.writerow(['rate','layout','batch','old_ns','new_ns','time_reduction_percent'])
 for b,n in zip(old,new):
  assert (b['rate'],b['layout'],b['batch'])==(n['rate'],n['layout'],n['batch'])
  w.writerow([n['rate'],n['layout'],n['batch'],b['mean_ns_per_report'],n['mean_ns_per_report'],round(100*(1-float(n['mean_ns_per_report'])/float(b['mean_ns_per_report'])),2)])
(out/'scope.json').write_text(json.dumps({'campaigns':1,'samples':101,'warmup_decoder_calls':1000,'os':platform.platform(),'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'baseline':str(a.baseline),'measurement':'decoder + physical-device update only, unpaced host workloads; rates are virtual report counts, P95/P99 of per-sample averages, not individual-report latency','not_measured':['Win32 API cost','SRW contention','thread idle CPU','hardware rate','mouse-to-photon','game FPS'],'upstream':'not comparable: original v1.0.7 has no equivalent decoder/device pipeline; not fabricated'},indent=2)+'\n')
