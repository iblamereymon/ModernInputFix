#pragma once

#include <cstdint>

namespace benchmark {
std::int64_t Ticks();
std::int64_t Frequency();
std::uint64_t ProcessCpuNs();
bool ConsumeEvent(void* event);

// File and CRT state is inspected after the real bootstrap returns. The
// scheduled writer is parked at the CRT boundary, before it can perform work.
extern bool failOpen;
extern unsigned opens, writes, writerStarts;
}
