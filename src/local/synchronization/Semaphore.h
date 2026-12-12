#pragma once
#include "common/Callbacks.h"
#include "common/Constants.h"

namespace nexora {
class Semaphore {
public:
    Semaphore() = default;
    ~Semaphore() { close(); }
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    Result create(const std::string& name, int initial = 1, int maximum = 1);
    Result open(const std::string& name);
    Result wait(int timeoutMs = TimeoutMs, const CancelToken& cancel = {});
    Result signal();
    bool isValid() const { return handle_ != nullptr; }
    void close();
    static void unlinkAbandoned(const std::string& name);

private:
    void* handle_{};
    std::string ownedName_;
};

class SemaphoreGuard {
public:
    explicit SemaphoreGuard(Semaphore& lock, int timeoutMs = TimeoutMs, const CancelToken& cancel = {})
        : lock_(lock), result_(lock.wait(timeoutMs, cancel)) {}
    ~SemaphoreGuard();
    SemaphoreGuard(const SemaphoreGuard&) = delete;
    SemaphoreGuard& operator=(const SemaphoreGuard&) = delete;
    explicit operator bool() const { return static_cast<bool>(result_); }
    const Result& result() const { return result_; }
private:
    Semaphore& lock_;
    Result result_;
};
}
