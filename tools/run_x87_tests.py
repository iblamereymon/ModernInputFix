#!/usr/bin/env python3
"""Execute independently assembled x86 camera fragments with production-planned scalar redirects. Not Windows/GTA execution."""
import pathlib,subprocess,json,os,shutil,errno,platform,sys
r=pathlib.Path(__file__).resolve().parents[1];o=r/'build/x87-execution';o.mkdir(parents=True,exist_ok=True);results=[]
def record(cmd):
 t=subprocess.run(list(map(str,cmd)),cwd=r,capture_output=True,text=True,timeout=120)
 print(t.stdout+t.stderr,end='',flush=True);results.append({'command':list(map(str,cmd)),'exit_code':t.returncode,'output':t.stdout+t.stderr})
 return t
mode='not executed';code=0
try:
 if platform.system()!='Linux':raise RuntimeError('Linux IA32 fixture runner unavailable on this OS')
 steps=[['as','--32','tests/fixtures/camera_mouse_blocks.S','-o',o/'fragments.o'],['objcopy','-O','binary','-j','.rodata',o/'fragments.o',o/'fragments.bin'],
 ['g++','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-DMIF_HOST_TESTING=1','-D_M_IX86=1','-Isrc','-Itests/support','tests/unit/camera_native_dataset.cpp','src/sensitivity_fix.cpp','src/logger.cpp','vendor/minhook/src/hde/hde32.c','-o',o/'dataset'],
 [o/'dataset',o/'fragments.bin',o/'cases.bin'],
 ['gcc','-m32','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-pic','-fno-pie','-fomit-frame-pointer','-nostdlib','-static','-no-pie','tests/integration/linux_x87_runner.c','tests/integration/linux_x87_entry.S','-o',o/'runner.elf']]
 for cmd in steps:
  t=record(cmd)
  if t.returncode:raise subprocess.CalledProcessError(t.returncode,cmd)
 try:
  t=record([o/'runner.elf',o/'cases.bin']);mode='native Linux IA32'
 except OSError as e:
  if e.errno!=errno.ENOEXEC:raise
  results.append({'native_attempt':'unsupported ELF32 execution','error':str(e)})
  emulator=os.environ.get('MIF_QEMU_I386') or shutil.which('qemu-i386')
  if not emulator:raise RuntimeError('ELF32 unavailable; install optional qemu-user or set MIF_QEMU_I386')
  mode='QEMU i386 user-mode emulation';record([emulator,'--version']);t=record([emulator,o/'runner.elf',o/'cases.bin'])
 code=t.returncode
except RuntimeError as e:print('SKIP:',e);results.append({'skip':str(e)});code=77
except subprocess.CalledProcessError as e:code=e.returncode
(o/'results.json').write_text(json.dumps({'scope':__doc__,'execution':mode,'cases':1000,'status':'SKIP' if code==77 else 'PASS' if code==0 else 'FAIL','results':results},indent=2)+'\n')
sys.exit(code)
