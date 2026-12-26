#!/usr/bin/env python3
"""0.3 source tests on host Win32/COM doubles; no Windows, GTA or hardware qualification."""
import argparse,json,pathlib,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--compiler',choices=['g++','cl'],default='g++');p.add_argument('--sanitize',choices=['address','thread']);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];out=root/('build/feature-tests'+('-'+a.sanitize if a.sanitize else ''));out.mkdir(parents=True,exist_ok=True)
common=['src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
programs={
'native_pipeline_policy':(['tests/unit/native_pipeline_policy_tests.cpp'],[None]),
'patch_transaction':(['tests/unit/patch_transaction_tests.cpp'],[None]),
'dpi_initialization':(['tests/unit/dpi_initialization_tests.cpp','src/dpi_awareness.cpp','src/logger.cpp','tests/support/windows_sync.cpp'],['async','unsupported','shcore','denied','unknown','window','aware']),
'modules':(['tests/unit/modules_tests.cpp','src/device_manager.cpp','src/raw_buffer.cpp'],[None]),
'config_v2':(['tests/unit/config_v2_tests.cpp','src/config.cpp'],[None]),
'dpi_scope':(['tests/unit/dpi_scope_tests.cpp','src/dpi_awareness.cpp','src/logger.cpp','tests/support/windows_sync.cpp'],[None]),
'cursor_clip':(['tests/unit/cursor_clip_tests.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/logger.cpp','tests/support/windows_sync.cpp'],[None]),
'legacy_thread':(['tests/unit/legacy_thread_tests.cpp','src/dpi_awareness.cpp','src/logger.cpp','tests/support/windows_sync.cpp'],[None]),
'sensitivity':(['tests/unit/sensitivity_tests.cpp','src/sensitivity_fix.cpp','src/logger.cpp'],[None]),
'mouse_contract':(['tests/unit/mouse_contract_tests.cpp',*common],['identity','unicode','format','buffered','failed_property','acquired_format','alias_lifetime','format_details','failed_format','failed_buffer','focus_acquire','focus_epoch','focus_event','focus_event_optout','focus_event_reacquire','focus_event_reuse','handoff_denied_state','handoff_denied_data','handoff_denied_poll','handoff_stable_alias','handoff_stable_fault','handoff_focus_alias','handoff_focus_optout','handoff_focus_window','handoff_focus_state','handoff_focus_data','handoff_focus_poll','native_failure','native_flags','caps_fallback','unaligned_mouse','unaligned_mouse2','refused_registration','refused_registration_no_fallback','fallback_disabled','slots','proxy_threads','capture_loss_camera','slots_camera','sdk_buttons','wildcard_button_order','named_buttons']),
'raw_modules':(['tests/unit/raw_modules_tests.cpp',*common],[None]),
'continuation':(['tests/unit/continuation_tests.cpp',*common],['wheel_screen','wheel_both','wheel_client_independent','background_release_wparam','wheel_small_negative','cursor_retry','post_diagnostic','failed_down_double','stop_before_clip_request','foreground_reacquire','epoch_reacquire','poll_focus','poll_capture','fault_reacquire','overlay_pause','native_target','inactive_target','native_setters','lost_setter','idempotent_acquire','fault_acquire_error','fault_no_fallback','data_focus','data_capture_failure','secondary_acquire_fail'])}
results=[]
for name,(sources,cases) in programs.items():
 folder=out/name;folder.mkdir(exist_ok=True);exe=folder/(name+'.exe' if a.compiler=='cl' else name)
 if a.compiler=='cl':
  if a.sanitize:p.error('GCC required for this sanitizer runner')
  cmd=['cl','/nologo','/DMIF_HOST_TESTING=1','/std:c++17','/EHsc','/W4','/WX','/Isrc','/Itests/support',*sources,'/Fe:'+str(exe),'/Fo:'+str(folder)+'\\']
 else:
  cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support',*sources,'-o',str(exe)]
  if a.sanitize:cmd+=['-fsanitize='+('address,undefined' if a.sanitize=='address' else 'thread'),'-fno-omit-frame-pointer','-g']
 r=subprocess.run(cmd,cwd=root,text=True,capture_output=True);print(r.stdout+r.stderr,end='',flush=True)
 if r.returncode:sys.exit(r.returncode)
 for case in cases:
  r=subprocess.run([str(exe)]+([case] if case else []),cwd=root,text=True,capture_output=True,timeout=90)
  print(r.stdout+r.stderr,end='',flush=True);results.append({'program':name,'case':case,'exit_code':r.returncode,'output':r.stdout+r.stderr})
  if r.returncode:
   (out/'results.json').write_text(json.dumps({'scope':__doc__,'results':results},indent=2)+'\n');sys.exit(r.returncode)
(out/'results.json').write_text(json.dumps({'scope':__doc__,'results':results},indent=2)+'\n')
print(f'PASS: {len(results)} feature scenario invocations')
