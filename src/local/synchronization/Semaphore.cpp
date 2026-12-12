#include "Semaphore.h"
#include "local/IpcNames.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <semaphore.h>
#endif

namespace nexora {
Result Semaphore::create(const std::string& name, int initial, int maximum) {
    close();
    if (initial < 0 || initial > 1 || maximum != 1)
        return Result::fail(ErrorCode::InvalidInput, "Expected a binary room semaphore.");
#ifdef _WIN32
    const auto key = wideName(name);
    handle_ = CreateSemaphoreW(nullptr, initial, maximum, key.c_str());
    const DWORD error = GetLastError();
    if (!handle_) return ipcError("CreateSemaphoreW", error);
    if (error == ERROR_ALREADY_EXISTS) {
        close();
        return ipcError("CreateSemaphoreW (room already exists)", error);
    }
#else
    ownedName_ = name;
    auto* sem = sem_open(name.c_str(), O_CREAT | O_EXCL, 0600, initial);
    if (sem == SEM_FAILED) {
        const int error = errno;
        ownedName_.clear();
        return ipcError("sem_open create", error);
    }
    handle_ = sem;
#endif
    return {};
}

Result Semaphore::open(const std::string& name) {
    close();
#ifdef _WIN32
    const auto key = wideName(name);
    handle_ = OpenSemaphoreW(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, key.c_str());
    if (!handle_) {
        const auto error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND ? noLocalRoom() : ipcError("OpenSemaphoreW", error);
    }
#else
    auto* sem = sem_open(name.c_str(), 0);
    if (sem == SEM_FAILED) {
        const int error = errno;
        return error == ENOENT ? noLocalRoom() : ipcError("sem_open", error);
    }
    handle_ = sem;
#endif
    return {};
}

Result Semaphore::wait(int timeoutMs, const CancelToken& cancel) {
    using namespace std::chrono;
    if (!handle_) return Result::fail(ErrorCode::ResourceError, "Room semaphore is unavailable.");
    const auto until = steady_clock::now() + milliseconds(timeoutMs);
    do {
        if (cancel && cancel->load())
            return Result::fail(ErrorCode::Cancelled, "Local chat cancelled.");
        const auto remaining = ceil<milliseconds>(until - steady_clock::now());
        const int slice = std::clamp<int>(static_cast<int>(remaining.count()), 0, 50);
#ifdef _WIN32
        const DWORD result = WaitForSingleObject(handle_, static_cast<DWORD>(slice));
        if (result == WAIT_OBJECT_0) return {};
        if (result != WAIT_TIMEOUT) return ipcError("WaitForSingleObject", GetLastError());
#else
        timespec ts{};
        clock_gettime(CLOCK_MONOTONIC, &ts);
        ts.tv_nsec += static_cast<long>(slice) * 1000000L;
        ts.tv_sec += ts.tv_nsec / 1000000000L;
        ts.tv_nsec %= 1000000000L;
        if (sem_clockwait(static_cast<sem_t*>(handle_), CLOCK_MONOTONIC, &ts) == 0) return {};
        const int error = errno;
        if (error != ETIMEDOUT && error != EINTR) return ipcError("sem_clockwait", error);
#endif
    } while (steady_clock::now() < until);
    return Result::fail(ErrorCode::Timeout, "The room lock timed out. Start a new local room.");
}

Result Semaphore::signal() {
    if (!handle_) return Result::fail(ErrorCode::ResourceError, "Room semaphore is unavailable.");
#ifdef _WIN32
    if (!ReleaseSemaphore(handle_, 1, nullptr)) return ipcError("ReleaseSemaphore", GetLastError());
#else
    if (sem_post(static_cast<sem_t*>(handle_)) != 0) return ipcError("sem_post", errno);
#endif
    return {};
}

void Semaphore::close() {
    if (!handle_) return;
#ifdef _WIN32
    CloseHandle(handle_);
#else
    sem_close(static_cast<sem_t*>(handle_));
    if (!ownedName_.empty()) sem_unlink(ownedName_.c_str());
    ownedName_.clear();
#endif
    handle_ = nullptr;
}

void Semaphore::unlinkAbandoned(const std::string& name) {
#ifdef _WIN32
    (void)name; // Windows destroys the object when the last handle closes.
#else
    sem_unlink(name.c_str());
#endif
}

SemaphoreGuard::~SemaphoreGuard() {
    if (result_) {
        auto release = lock_.signal();
        if (!release) std::fprintf(stderr, "Local lock release: %s\n", release.detail.c_str());
    }
}
}
