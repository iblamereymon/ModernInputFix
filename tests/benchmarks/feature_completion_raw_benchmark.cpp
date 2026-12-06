// Raw Input packet and window APIs are explicit doubles. The capture routines,
// accumulator, diagnostics, and capture-worker loop are from the source snapshot.
#include "feature_completion_boundary.h"
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#include MIF_RAW_SOURCE_PATH

namespace legacy {
HWND TargetWindow() { return reinterpret_cast<HWND>(1); }
void TrackCursor() {}
void PostButtons(USHORT, LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
}

namespace {
using namespace std::chrono_literals;
constexpr auto kDeadline = 15s;
constexpr unsigned kWarmup = 3;
constexpr unsigned kPacketBytes = 40;
constexpr std::array<unsigned, 7> kReportCounts{125, 250, 500, 1000, 2000, 4000, 8000};

void Require(bool value, const char* message) {
    if (value) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::fflush(stderr);
    std::abort();
}

bool buffered = false;

bool StartDiagnostics(const char* profile) {
    const bool off = std::strcmp(profile, "off") == 0;
    const bool on = std::strcmp(profile, "on") == 0;
    const bool latency = std::strcmp(profile, "latency_only") == 0;
    const bool failed = std::strcmp(profile, "open_failed") == 0;
    Require(off || on || latency || failed, "unknown diagnostics profile");

    mif::Settings settings;
    settings.logErrors = false;
    settings.logInputStatistics = on || failed;
    settings.logLatencyStatistics = on || latency || failed;
    // Minimize unrelated focus/registration policy differences at the doubles.
    settings.fixStuckButtons = false;
    settings.fixCursorClip = false;
    // Publish the complete immutable bootstrap request exactly once.
    settings.bufferedInput = buffered;
    mif::PublishSettings(settings);
    benchmark::failOpen = failed;
#if defined(MIF_BENCH_BASELINE)
    const bool started = mif::StartDiagnostics(L"benchmark.log",
        settings.debug || settings.logInputStatistics, settings.logErrors);
    const bool writer = on;
    const bool histograms = !off;
#else
    const bool started = mif::StartDiagnostics(L"benchmark.log", settings);
    const bool writer = on || latency;
    const bool histograms = writer;
    const auto state = mif::EffectiveRuntimeDiagnostics();
    const auto phase = writer ? mif::DiagnosticPhase::Running :
        failed ? mif::DiagnosticPhase::OpenFailed : mif::DiagnosticPhase::Disabled;
    Require(state.phase == phase, "effective diagnostics writer phase");
    Require(state.Has(mif::DiagnosticCategory::InputStatistics) == on &&
            state.Has(mif::DiagnosticCategory::LatencyStatistics) == histograms,
            "effective diagnostics categories");
#endif
    Require(started != failed, "real StartDiagnostics return value");
    Require(benchmark::opens == static_cast<unsigned>(writer || failed), "sink open attempts");
    Require(benchmark::writerStarts == static_cast<unsigned>(writer), "parked writer invocation");
    Require((benchmark::writes != 0) == writer, "successful writer bootstrap header");
    return histograms;
}

class CaptureWorker {
public:
    CaptureWorker() {
        instance_ = this;
        fake::threadFailure = false;
        fake::getMessageOverride = &GetMessage;
        Require(rawmouse::Start() && !rawmouse::CaptureStopped(), "production capture becomes Ready");
    }

    ~CaptureWorker() {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            changed_.notify_all();
        }
        // The parent process enforces a deadline around the complete executable.
        fake::JoinWorkers();
        fake::getMessageOverride = nullptr;
        instance_ = nullptr;
    }

    void DrainQueue() {
        std::unique_lock<std::mutex> lock(mutex_);
        queued_ = true;
        changed_.notify_all();
        Require(changed_.wait_for(lock, kDeadline, [&] { return !queued_; }), "capture queue drain deadline");
    }

private:
    static int GetMessage(MSG* message) {
        auto& fixture = *instance_;
        std::unique_lock<std::mutex> lock(fixture.mutex_);
        for (;;) {
            fixture.changed_.wait(lock, [&] { return fixture.stopping_ || fixture.queued_; });
            if (fixture.stopping_) return 0;
            const auto result = GetQueuedMessageW(message);
            if (result) return result;
            fixture.queued_ = false;
            fixture.changed_.notify_all();
        }
    }

    static inline CaptureWorker* instance_ = nullptr;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool queued_ = false, stopping_ = false;
};

struct Slot {
    int index = rawmouse::kInvalidSlot;
    HANDLE event = nullptr;

    void Open() {
        index = rawmouse::AcquireSlot();
        Require(index != rawmouse::kInvalidSlot, "reserve production consumer slot");
#if defined(MIF_BENCH_BASELINE)
        rawmouse::SetConsumerEnabled(index, true);
#else
        Require(rawmouse::SetConsumerEnabled(index, true), "verified Raw registration activates candidate consumer");
#endif
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        Require(event && rawmouse::SetNotificationEvent(index, event), "register production consumer notification");
        Require(!benchmark::ConsumeEvent(event), "new event initially clear");
    }

    ~Slot() {
        if (index == rawmouse::kInvalidSlot) return;
        rawmouse::ReleaseSlot(index);
        Require(!event || CloseHandle(event), "close caller-owned event");
    }

    MouseSample Read() const {
        MouseSample result;
        rawmouse::Take(index, &result);
        return result;
    }

    unsigned ConsumeNotification() const {
        Require(benchmark::ConsumeEvent(event), "each consumer receives its event");
        Require(!benchmark::ConsumeEvent(event), "auto-reset event is clear after one wait");
        return 1;
    }
};

struct Delivery {
    std::int64_t x = 0, y = 0, wheel = 0, horizontalWheel = 0;
    unsigned buttons = 0, reads = 0, empty = 0, events = 0;

    bool Add(const MouseSample& sample) {
        x += sample.x;
        y += sample.y;
        wheel += sample.wheel;
        horizontalWheel += sample.horizontalWheel;
        buttons |= sample.buttons;
        ++reads;
        const bool movement = sample.x || sample.y || sample.wheel || sample.horizontalWheel;
        if (!movement) ++empty;
        return movement;
    }

    void Check(unsigned count) const {
        const auto reports = static_cast<std::int64_t>(count);
        const auto odd = reports / 2, multipleOfThree = (reports + 2) / 3;
        Require(x == 3 * (reports - odd) - 5 * odd && y == 11 * multipleOfThree - 7 * (reports - multipleOfThree) &&
                wheel == -120 * ((reports + 17) / 20) && horizontalWheel == 120 * ((reports + 16) / 20) &&
                buttons == 1 && empty > 0,
                "per-consumer signed movement, wheels, latch and empty read conserved");
    }
};

RAWMOUSE Report(unsigned index) {
    RAWMOUSE report{};
    report.lLastX = index % 2 ? -5 : 3;
    report.lLastY = index % 3 ? -7 : 11;
    switch (index % 20) {
    case 0: report.usButtonFlags = RI_MOUSE_LEFT_BUTTON_DOWN; break;
    case 1: report.usButtonFlags = RI_MOUSE_LEFT_BUTTON_UP; break;
    case 2: report.usButtonFlags = RI_MOUSE_WHEEL; report.usButtonData = static_cast<USHORT>(-120); break;
    case 3: report.usButtonFlags = RI_MOUSE_HWHEEL; report.usButtonData = 120; break;
    }
    return report;
}

void Emit(const RAWMOUSE& report) {
    fake::rawPacket.data.mouse = report;
    rawmouse::ReadRawInput(nullptr);
}

void MakeQueue(const std::vector<RAWMOUSE>& reports) {
    boundary::rawBufferStream = true;
    boundary::rawBufferPacketBytes = kPacketBytes;
    boundary::rawBuffer.assign(reports.size() * kPacketBytes, 0);
    for (std::size_t i = 0; i < reports.size(); ++i) {
        auto* packet = boundary::rawBuffer.data() + i * kPacketBytes;
        std::memcpy(packet + 4, &kPacketBytes, 4);
        std::memcpy(packet + 20, &reports[i].usButtonFlags, 2);
        std::memcpy(packet + 22, &reports[i].usButtonData, 2);
        std::memcpy(packet + 28, &reports[i].lLastX, 4);
        std::memcpy(packet + 32, &reports[i].lLastY, 4);
    }
}

class Readers {
public:
    Readers(const std::vector<Slot>& slots, bool enabled) : slots_(slots) {
        if (enabled) {
            for (unsigned i = 0; i < slots_.size(); ++i) threads_.emplace_back([this, i] { ReadLoop(i); });
        }
    }

    ~Readers() {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            changed_.notify_all();
        }
        for (auto& reader : threads_) reader.join();
    }

    void Run(const std::vector<RAWMOUSE>& reports) {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            progressed_ = parked_ = complete_ = 0;
            tailReady_ = false;
            publication_ = 0;
            stopPolling_ = false;
            ++sequence_;
            changed_.notify_all();
        }
        for (std::size_t i = 0; i + 1 < reports.size(); ++i) {
            Emit(reports[i]);
            if (i % 32 == 0 || i == reports.size() / 2) {
                const std::lock_guard<std::mutex> lock(mutex_);
                ++publication_;
                changed_.notify_all();
            }
            if (i == reports.size() / 2) WaitFor(progressed_);
        }
        // Readers poll while production runs. Leave the last publication for
        // the notification contract so that Take cannot drain its pending bit.
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stopPolling_ = true;
            changed_.notify_all();
        }
        WaitFor(parked_);
        Emit(reports.back());
        rawmouse::SignalNotification();

        std::unique_lock<std::mutex> lock(mutex_);
        tailReady_ = true;
        changed_.notify_all();
        Require(changed_.wait_for(lock, kDeadline, [&] { return complete_ == slots_.size(); }),
                "concurrent consumers finish each burst within deadline");
    }

    const Delivery& Result(unsigned index) const { return deliveries_[index]; }

private:
    void WaitFor(const unsigned& count) {
        std::unique_lock<std::mutex> lock(mutex_);
        Require(changed_.wait_for(lock, kDeadline, [&] { return count == slots_.size(); }),
                "concurrent consumer progress/tail deadline");
    }

    void ReadLoop(unsigned index) {
        unsigned previous = 0;
        for (;;) {
            std::unique_lock<std::mutex> lock(mutex_);
            changed_.wait(lock, [&] { return stopping_ || sequence_ != previous; });
            if (stopping_) return;
            previous = sequence_;
            Delivery result;
            bool progressed = false;
            unsigned observed = 0;
            for (;;) {
                // Pace read attempts without serializing Take against actual
                // publication. The producer proceeds while readers run.
                changed_.wait(lock, [&] { return stopPolling_ || publication_ != observed; });
                if (stopPolling_) break;
                observed = publication_;
                lock.unlock();
                const bool movement = result.Add(slots_[index].Read());
                lock.lock();
                if (movement && !progressed) {
                    progressed = true;
                    ++progressed_;
                    changed_.notify_all();
                }
            }
            ++parked_;
            changed_.notify_all();
            changed_.wait(lock, [&] { return tailReady_; });
            lock.unlock();

            result.events = slots_[index].ConsumeNotification();
            Require(result.Add(slots_[index].Read()), "last publication delivered after consumer pre-tail barrier");
            Require(!result.Add(slots_[index].Read()), "empty read after concurrent completion");
            lock.lock();
            deliveries_[index] = result;
            ++complete_;
            changed_.notify_all();
        }
    }

    const std::vector<Slot>& slots_;
    std::vector<std::thread> threads_;
    std::array<Delivery, 8> deliveries_{};
    std::mutex mutex_;
    std::condition_variable changed_;
    unsigned sequence_ = 0, publication_ = 0, progressed_ = 0, parked_ = 0, complete_ = 0;
    bool tailReady_ = false, stopPolling_ = false, stopping_ = false;
};

struct Observation {
    std::int64_t ticks = 0, x = 0, y = 0, wheel = 0, horizontalWheel = 0;
    std::uint64_t reads = 0, empty = 0;
    unsigned notifications = 0, individual = 0, batch = 0, controls = 0;
};

void CheckAndSum(Observation& row, const Delivery& result, unsigned reports, unsigned events) {
    result.Check(reports);
    Require(result.events == events, "literal notification count per consumer");
    row.x += result.x;
    row.y += result.y;
    row.wheel += result.wheel;
    row.horizontalWheel += result.horizontalWheel;
    row.reads += result.reads;
    row.empty += result.empty;
    row.notifications += result.events;
}

std::uint64_t Count(mif::LatencyMetric metric) {
    return mif::InputLatency(metric).Snapshot().count;
}

unsigned DrainReportCount() {
    unsigned reportCount = 0;
    mif::DrainDiagnostics([](mif::Event event, unsigned count, unsigned, void* data) noexcept {
        if (event == mif::Event::InputReports) *static_cast<unsigned*>(data) = count;
    }, &reportCount);
    return reportCount;
}

void Measure(const char* path, unsigned consumers, unsigned samples, bool histograms, bool counters) {
    const bool event = std::strcmp(path, "event") == 0;
    const bool queued = buffered || std::strcmp(path, "individual_burst") == 0;
    const bool contended = std::strcmp(path, "contended") == 0;
    Require(event || queued || contended, "known workload path");
    CaptureWorker worker;
    Require(!queued || rawmouse::g_bufferedActive == buffered, "requested raw queue mode is active");
    std::vector<Slot> slots(consumers);
    for (auto& slot : slots) slot.Open();

    fake::rawReadable = true;
    fake::rawCopied = sizeof(RAWINPUT);
    fake::rawPacket.header.dwType = RIM_TYPEMOUSE;
    fake::rawPacket.header.dwSize = sizeof(RAWINPUT);
    fake::streamRawMessages = queued;

    Readers readers(slots, contended);
    const auto hz = benchmark::Frequency();
    Require(hz > 0, "positive clock frequency");
    for (const unsigned count : kReportCounts) {
        std::vector<RAWMOUSE> reports;
        reports.reserve(count);
        for (unsigned i = 0; i < count; ++i) reports.push_back(Report(i));
        if (queued) MakeQueue(reports);

        const auto run = [&] {
            for (const auto& slot : slots) rawmouse::Reset(slot.index);
            fake::rawReads = boundary::bufferCalls = fake::streamTimerDispatches = 0;
            if (queued) {
                boundary::rawBufferOffset = 0;
                boundary::rawBufferCount = fake::queuedRawMessages = count;
                fake::streamTimerPending = true;
            }

            Observation row;
            Delivery delivery;
            const auto begin = benchmark::Ticks();
            if (contended) {
                readers.Run(reports);
            } else if (event) {
                for (const auto& report : reports) {
                    Emit(report);
                    rawmouse::SignalNotification();
                    delivery.events += slots[0].ConsumeNotification();
                    Require(delivery.Add(slots[0].Read()), "individually read reports deliver nonempty samples");
                }
            } else {
                worker.DrainQueue();
                delivery.events = slots[0].ConsumeNotification();
                Require(delivery.Add(slots[0].Read()), "queued reports deliver nonempty samples");
            }
            if (!contended) Require(!delivery.Add(slots[0].Read()), "following serial read is empty");
            row.ticks = benchmark::Ticks() - begin;
            Require(row.ticks > 0, "positive measured burst ticks");
            if (contended) {
                for (unsigned i = 0; i < consumers; ++i) CheckAndSum(row, readers.Result(i), count, 1);
            } else {
                CheckAndSum(row, delivery, count, event ? count : 1);
            }
            row.individual = fake::rawReads;
            row.batch = boundary::bufferCalls;
            row.controls = fake::streamTimerDispatches;
            Require(!queued || (boundary::rawBufferCount == 0 && row.controls == 1), "queued reports drained and timer serviced");
            Require(buffered ? row.individual > 0 && row.individual <= count && row.batch > 0 :
                    row.individual == count && row.batch == 0, "requested individual/buffered acquisition exercised");
            Require(!rawmouse::CaptureStopped(), "capture remains healthy");
            return row;
        };

        for (unsigned i = 0; i < kWarmup; ++i) static_cast<void>(run());
        DrainReportCount();
        const auto processingBefore = Count(mif::LatencyMetric::CaptureProcessing);
        const auto ageBefore = Count(mif::LatencyMetric::OldestInputAge);
        const auto decodeBefore = Count(mif::LatencyMetric::BufferedDecode);
        const auto burstBefore = Count(mif::LatencyMetric::RawBurst);
        std::vector<Observation> results(samples);
        const auto cpuStart = benchmark::ProcessCpuNs();
        for (auto& row : results) row = run();
        const auto cpu = benchmark::ProcessCpuNs() - cpuStart;

        const auto processing = Count(mif::LatencyMetric::CaptureProcessing) - processingBefore;
        const auto age = Count(mif::LatencyMetric::OldestInputAge) - ageBefore;
        const auto decode = Count(mif::LatencyMetric::BufferedDecode) - decodeBefore;
        const auto burst = Count(mif::LatencyMetric::RawBurst) - burstBefore;
        const unsigned observedReports = DrainReportCount();
        const auto totalReports = static_cast<std::uint64_t>(samples) * count;
        Require(processing == (histograms ? totalReports : 0), "exact capture histogram admission");
        Require(histograms ? age >= static_cast<std::uint64_t>(samples) * consumers : age == 0,
                "age histograms reflect effective diagnostics");
        Require((decode != 0) == (histograms && buffered) && (burst != 0) == (histograms && queued),
                "only active queue paths produce decode and burst histograms");
        Require(observedReports == (counters ? totalReports : 0), "exact input statistics admission");

        for (unsigned i = 0; i < samples; ++i) {
            const auto& row = results[i];
            std::printf("%u,%u,%lld,%lld,%lld,%lld,%lld,%lld,%llu,%llu,%u,%u,%u,%u\n",
                count, i + 1, static_cast<long long>(row.ticks), static_cast<long long>(hz),
                static_cast<long long>(row.x), static_cast<long long>(row.y), static_cast<long long>(row.wheel),
                static_cast<long long>(row.horizontalWheel), static_cast<unsigned long long>(row.reads),
                static_cast<unsigned long long>(row.empty), row.notifications, row.individual, row.batch, row.controls);
        }
        std::fprintf(stderr,
            "workload,%u,%llu,%llu,%llu,%llu,%llu,%u\n", count,
            static_cast<unsigned long long>(cpu), static_cast<unsigned long long>(processing),
            static_cast<unsigned long long>(age), static_cast<unsigned long long>(decode),
            static_cast<unsigned long long>(burst), observedReports);
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const unsigned consumers = static_cast<unsigned>(std::strtoul(argv[3], nullptr, 10));
    const unsigned samples = static_cast<unsigned>(std::strtoul(argv[4], nullptr, 10));
    const bool contended = std::strcmp(argv[1], "contended") == 0;
    Require(samples >= 3 && samples <= 10001, "benchmark sample count");
    Require(consumers == 1 || (contended && (consumers == 4 || consumers == 8)), "benchmark consumer count");
    buffered = std::strcmp(argv[1], "buffered_burst") == 0;
    const bool histograms = StartDiagnostics(argv[2]);
    bool counters = std::strcmp(argv[2], "on") == 0;
#if defined(MIF_BENCH_BASELINE)
    counters = counters || std::strcmp(argv[2], "open_failed") == 0;
#endif
    std::fprintf(stderr, "diagnostics,%u,%u,%u,%u,%u\n", benchmark::opens, benchmark::writes,
                 benchmark::writerStarts, histograms ? 1u : 0u, counters ? 1u : 0u);
    std::puts("reports,sample,ticks,qpc_hz,x,y,wheel,horizontal_wheel,consumer_reads,empty_reads,notifications,individual_calls,buffer_calls,controls");
    Measure(argv[1], consumers, samples, histograms, counters);
    return 0;
}
