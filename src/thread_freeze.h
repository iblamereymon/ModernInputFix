#pragma once

// Held around every MinHook call that suspends the other threads of the
// process (enable, disable, remove, uninitialize). Two plugins that suspend
// all threads at once from different threads suspend each other and the game
// hangs, before its window appears when it happens at start-up. The mutex is
// named per process and shared by every plugin that takes it around its
// thread freezes; a holder suspended by a plugin that does not take it is
// waited for only so long. Callers must skip patching unless owns_lock() is true.
class ThreadFreezeLock {
public:
    explicit ThreadFreezeLock(unsigned long timeoutMs=10000);
    ~ThreadFreezeLock();
    bool owns_lock() const noexcept { return owned; }
    unsigned long failure_code() const noexcept { return errorCode; }
    ThreadFreezeLock(const ThreadFreezeLock&) = delete;
    ThreadFreezeLock& operator=(const ThreadFreezeLock&) = delete;

private:
    void* mutex;
    bool owned;
    unsigned long errorCode;
};
