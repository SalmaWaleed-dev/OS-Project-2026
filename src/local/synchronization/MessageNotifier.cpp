#include "MessageNotifier.h"
#include "local/IpcNames.h"
#include <cstdio>
#include <exception>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <semaphore.h>
#endif

namespace nexora {
namespace {
std::string eventName(const std::string& room, EventKey key) {
    return ipcName(room, "User_" + std::to_string(key.id) + "_" +
                         std::to_string(key.generation) + "_Event");
}
}

Result MessageNotifier::createUserEvent(const std::string& roomId, uint32_t id, uint32_t generation) {
    close();
    const auto name = eventName(roomId, {id, generation});
#ifdef _WIN32
    const auto key = wideName(name);
    event_ = CreateEventW(nullptr, FALSE, FALSE, key.c_str());
    const auto error = GetLastError();
    if (!event_ || error == ERROR_ALREADY_EXISTS) {
        close();
        return ipcError("CreateEventW (user)", error);
    }
    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stopEvent_) {
        const auto stopError = GetLastError();
        close();
        return ipcError("CreateEventW (stop)", stopError);
    }
#else
    name_ = name;
    auto* sem = sem_open(name.c_str(), O_CREAT | O_EXCL, 0600, 0);
    if (sem == SEM_FAILED) return ipcError("sem_open user event", errno);
    event_ = sem;
    stopping_ = false;
#endif
    return {};
}

Recipients MessageNotifier::snapshotLocked(const SharedData& data) {
    Recipients recipients{};
    size_t i = 0;
    for (const auto& u : data.users)
        if (u.active) recipients[i++] = {u.userId, u.generation};
    return recipients;
}

bool MessageNotifier::notifyUser(const std::string& roomId, EventKey key) {
    const auto name = eventName(roomId, key);
#ifdef _WIN32
    HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, wideName(name).c_str());
    if (!event) return false;
    const bool success = SetEvent(event) != FALSE;
    CloseHandle(event);
#else
    auto* sem = sem_open(name.c_str(), 0);
    if (sem == SEM_FAILED) return false;
    int pending = 0;
    // Wakeups are hints. Concurrent senders may contribute extra wakeups.
    const bool success = sem_getvalue(sem, &pending) == 0 && (pending > 0 || sem_post(sem) == 0);
    sem_close(sem);
#endif
    return success;
}

void MessageNotifier::notifyUsers(const std::string& roomId, const Recipients& users) noexcept {
    // A recipient can have closed its event just after we took the snapshot.
    // Neither that race nor a missing signal can roll back an accepted message.
    try {
        for (const auto& key : users)
            if (key.id) notifyUser(roomId, key);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Local event dispatch failed: %s. Periodic drain remains active.\n", e.what());
    }
}

void MessageNotifier::unlinkAbandoned(const std::string& roomId, EventKey key) {
#ifdef _WIN32
    (void)roomId;
    (void)key;
#else
    if (key.id) sem_unlink(eventName(roomId, key).c_str());
#endif
}

Wake MessageNotifier::waitForNotification(int timeoutMs) {
    if (!event_) return Wake::Failure;
#ifdef _WIN32
    const HANDLE handles[] = {stopEvent_, event_};
    switch (WaitForMultipleObjects(2, handles, FALSE, static_cast<DWORD>(timeoutMs))) {
    case WAIT_OBJECT_0: return Wake::Stop;
    case WAIT_OBJECT_0 + 1: return Wake::Notification;
    case WAIT_TIMEOUT: return Wake::HealthCheck;
    default: return Wake::Failure;
    }
#else
    if (stopping_) return Wake::Stop;
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    ts.tv_nsec += static_cast<long>(timeoutMs % 1000) * 1000000L;
    ts.tv_sec += timeoutMs / 1000 + ts.tv_nsec / 1000000000L;
    ts.tv_nsec %= 1000000000L;
    int rc;
    do {
        rc = sem_clockwait(static_cast<sem_t*>(event_), CLOCK_MONOTONIC, &ts);
    } while (rc && errno == EINTR && !stopping_);
    const int error = errno;
    if (stopping_) return Wake::Stop;
    if (!rc) return Wake::Notification;
    return error == ETIMEDOUT ? Wake::HealthCheck : Wake::Failure;
#endif
}

void MessageNotifier::requestStop() {
    if (!event_) return;
#ifdef _WIN32
    if (stopEvent_) SetEvent(stopEvent_);
#else
    stopping_ = true;
    sem_post(static_cast<sem_t*>(event_));
#endif
}

void MessageNotifier::close() {
#ifdef _WIN32
    if (event_) CloseHandle(event_);
    if (stopEvent_) CloseHandle(stopEvent_);
    stopEvent_ = nullptr;
#else
    if (event_) {
        sem_close(static_cast<sem_t*>(event_));
        sem_unlink(name_.c_str());
    }
    name_.clear();
#endif
    event_ = nullptr;
}
}
