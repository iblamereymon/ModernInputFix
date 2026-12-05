#pragma once

#include "config.h"
#include "logger.h"
#include "thread_crt_stub.h"

namespace diagnostics_fixture {
// Call exactly once before the fixture starts producers. The shared Win32
// doubles accept the file/header and worker handle while this CRT boundary
// leaves the real writer callback parked for the process lifetime.
inline bool StartParkedDiagnostics(const mif::Settings& settings) noexcept {
    parkWriter=true;
    const bool started=mif::StartDiagnostics(L"fixture.log",settings);
    parkWriter=false;
    return started;
}
}
