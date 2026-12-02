#!/usr/bin/env python3
"""Reject a missing producer transaction and premature proxy event publication."""
import json,pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1];out=root/'build/integrity-mutations';out.mkdir(parents=True,exist_ok=True)
raw=(root/'src/raw_input.cpp').read_text();mouse=(root/'src/mouse_device.cpp').read_text()
old='''        Accumulator& slot=g_accumulators[index];SlotLock lock(slot);
        if(!slot.active||!slot.receiving)'''
begin=raw.index('void AccumulateMouse(');finish=raw.index('// Reads one WM_INPUT payload.',begin)
segment=raw[begin:finish];assert segment.count(old)==1
badraw=raw[:begin]+segment.replace(old,old.replace('SlotLock lock(slot);',''),1)+raw[finish:]
start=mouse.index('HRESULT STDMETHODCALLTYPE RawMouseDevice::SetEventNotification(HANDLE event) {')
end=mouse.index('\nHRESULT STDMETHODCALLTYPE RawMouseDevice::SetCooperativeLevel',start)
badmouse=mouse[:start]+'''HRESULT STDMETHODCALLTYPE RawMouseDevice::SetEventNotification(HANDLE event) {
    m_notificationEvent = event;
    rawmouse::SetNotificationEvent(m_slot,event);
    return m_inner->SetEventNotification(event);
}
'''+mouse[end:]
cases=[('missing_producer_guard',badraw,'MIF_RAW_SOURCE_PATH','tests/unit/raw_input_concurrency_tests.cpp'),('premature_event_publication',badmouse,'MIF_MOUSE_SOURCE_PATH','tests/unit/mouse_notification_tests.cpp')]
results=[]
for name,source,macro,test in cases:
 path=out/(name+'.cpp');path.write_text(source);exe=out/name
 build=subprocess.run(['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-Isrc','-Itests/support',f'-D{macro}="{path}"',test,'src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp','src/device_manager.cpp','src/raw_buffer.cpp','-o',str(exe)],cwd=root,text=True,capture_output=True)
 if build.returncode:print(build.stdout+build.stderr);sys.exit(build.returncode)
 run=subprocess.run([str(exe)],cwd=root,text=True,capture_output=True,timeout=20)
 if run.returncode!=1 or 'FAIL:' not in run.stdout+run.stderr:print(run.stdout+run.stderr);sys.exit(1)
 results.append({'mutation':name,'exit_code':run.returncode,'output':run.stdout+run.stderr})
 print('DETECTED:',name,(run.stdout+run.stderr).strip())
(out/'results.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS: both input/notification mutations rejected; production files unchanged')
