#!/usr/bin/env python3
"""Behavioral mutation checks for the 0.3.1 proxy/UI fixes; host API doubles only."""
import json
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'build/continuation-mutations'
out.mkdir(parents=True, exist_ok=True)
mouse = (root / 'src/mouse_device.cpp').read_text()
legacy = (root / 'src/legacy_messages.cpp').read_text()

def once(source, before, after):
    if source.count(before) != 1:
        raise RuntimeError('Mutation anchor must match exactly once: ' + before)
    return source.replace(before, after, 1)

start = mouse.index('HRESULT STDMETHODCALLTYPE RawMouseDevice::SetCooperativeLevel')
end = mouse.index('HRESULT STDMETHODCALLTYPE RawMouseDevice::GetObjectInfo', start)
section = once(mouse[start:end], '    DeviceStateLock stateLock(m_stateLock);',
               '    DeviceStateLock stateLock(m_stateLock);\n    legacy::SetTargetWindow(window);')
wrong_target = mouse[:start] + section + mouse[end:]
cache_before = '''    if (PostChecked(window, WM_MOUSEMOVE, CurrentKeyFlags(),
                    MAKELPARAM(static_cast<WORD>(position.x), static_cast<WORD>(position.y)))) {'''
cache_after = cache_before.replace('position.y)))) {', 'position.y))) || true) {')
cases = [
    ('missed_focus_epoch', 'MIF_MOUSE_SOURCE_PATH', once(mouse, 'bool RawMouseDevice::ReconcileFocus() {',
      'bool RawMouseDevice::ReconcileFocus() {\n    return false;'), 'epoch_reacquire'),
    ('secondary_window_publication', 'MIF_MOUSE_SOURCE_PATH', wrong_target, 'native_target'),
    ('premature_cursor_cache', 'MIF_LEGACY_SOURCE_PATH', once(legacy, cache_before, cache_after), 'cursor_retry'),
    ('client_clamped_wheel', 'MIF_LEGACY_SOURCE_PATH', once(legacy, '    if (!GetCursorPos(&screen))',
      '    if (!CursorPosition(window,&screen)||!ClientToScreen(window,&screen))'), 'wheel_screen'),
    ('native_cached_gate', 'MIF_MOUSE_SOURCE_PATH', once(mouse,
      '    if (m_passthrough)\n        return m_inner->SetDataFormat(format);',
      '    if (m_passthrough&&m_acquired)return DIERR_ACQUIRED;\n    if (m_passthrough)\n        return m_inner->SetDataFormat(format);'), 'native_setters')]
common = ['src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp',
          'src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp',
          'src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
results = []
for name, macro, source, case in cases:
    path = out / (name + '.cpp')
    path.write_text(source)
    executable = out / name
    command = ['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror',
               '-pthread','-Isrc','-Itests/support',f'-D{macro}="{path}"',
               'tests/unit/continuation_tests.cpp',*common,'-o',str(executable)]
    build = subprocess.run(command, cwd=root, capture_output=True, text=True)
    if build.returncode:
        print(build.stdout + build.stderr)
        sys.exit(build.returncode)
    run = subprocess.run([str(executable),case],cwd=root,capture_output=True,text=True,timeout=30)
    output = run.stdout + run.stderr
    if run.returncode != 1 or 'FAIL:' not in output:
        print(output)
        sys.exit('FAIL: mutation was not rejected: '+name)
    results.append({'mutation':name,'case':case,'exit_code':run.returncode,'output':output})
    print('DETECTED:',name,output.strip(),flush=True)
(out/'results.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS: all five continuation regressions rejected; runtime files unchanged')
