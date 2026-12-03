# Native integration gates

windows_startup_smoke.cpp uses actual Windows headers, SRW/CV, CRT workers, handles and priority.
The native runner excludes tests/support and refuses Linux. It has not been built/executed here.
Full loader/GTA/DirectInput/overlay/hardware tests remain TEST_PLAN W01–W10 and P1_VALIDATION_WINDOWS.
Record exact versions/hashes and observations; neither mocked source tests nor startup smoke is
release acceptance. No successful game session or physical benchmark is included.
