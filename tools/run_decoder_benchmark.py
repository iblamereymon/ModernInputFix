#!/usr/bin/env python3
"""Synthetic decoder-only workload; no Win32 API, device rate or input-latency measurement."""
import pathlib,subprocess
root=pathlib.Path(__file__).resolve().parents[1];out=root/'build/benchmarks';out.mkdir(parents=True,exist_ok=True)
exe=out/'decoder-benchmark'
subprocess.run(['g++','-std=c++17','-O3','-Wall','-Wextra','-Wpedantic','-Werror','-Isrc','tests/benchmarks/raw_decoder_benchmark.cpp','src/raw_buffer.cpp','-o',str(exe)],cwd=root,check=True)
result=subprocess.run([str(exe)],cwd=root,capture_output=True,text=True,check=True)
(out/'decoder.csv').write_text(result.stdout);print(__doc__);print(result.stdout,end='')
