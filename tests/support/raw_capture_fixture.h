#pragma once

#include "../../src/raw_input.h"
#include "windows.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>

namespace mif_test {

// Start and stop the actual worker through RawStartup. The fake GetMessage
// parks it between tests and can run its normal pump over a finite fake queue.
class RawCaptureFixture {
public:
    RawCaptureFixture() {
        std::unique_lock<std::mutex> lock(mutex_);
        instance_ = this;
        fake::threadFailure = false;
        fake::getMessageOverride = &GetMessage;
    }

    ~RawCaptureFixture() {
        Stop();
    }

    RawCaptureFixture(const RawCaptureFixture&) = delete;
    RawCaptureFixture& operator=(const RawCaptureFixture&) = delete;

    bool Start() {
        return rawmouse::Start();
    }

    void RunQueuedMessages() {
        std::unique_lock<std::mutex> lock(mutex_);
        queued_ = true;
        changed_.notify_all();
        if (!changed_.wait_for(lock, std::chrono::seconds(5), [&] { return !queued_; })) {
            lock.unlock();
            std::fputs("FAIL: capture worker did not complete the fake message queue\n", stderr);
            std::exit(1);
        }
    }

    void Stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) return;
            stop_ = true;
            changed_.notify_all();
        }
        fake::JoinWorkers();
        fake::getMessageOverride = nullptr;
        instance_ = nullptr;
    }

private:
    static int GetMessage(MSG* message) {
        auto& fixture = *instance_;
        std::unique_lock<std::mutex> lock(fixture.mutex_);
        for (;;) {
            fixture.changed_.wait(lock, [&] { return fixture.stop_ || fixture.queued_; });
            if (fixture.stop_) return 0;
            const auto result = GetQueuedMessageW(message);
            if (result != 0) return result;
            fixture.queued_ = false;
            fixture.changed_.notify_all();
        }
    }

    static inline RawCaptureFixture* instance_ = nullptr;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool queued_ = false;
    bool stop_ = false;
};

inline RawCaptureFixture& EnsureRawCapture() {
    static RawCaptureFixture fixture;
    if (!fixture.Start()) {
        std::fputs("FAIL: raw capture fixture never became ready\n", stderr);
        std::exit(1);
    }
    return fixture;
}

inline int AcquireConsumer() {
    EnsureRawCapture();
    const int slot = rawmouse::AcquireSlot();
    if (slot != rawmouse::kInvalidSlot && !rawmouse::SetConsumerEnabled(slot, true)) {
        std::fputs("FAIL: raw capture fixture could not enable consumer\n", stderr);
        std::exit(1);
    }
    return slot;
}

} // namespace mif_test
