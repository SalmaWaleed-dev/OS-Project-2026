#include "LocalChatSession.h"
#include "IpcNames.h"
#include "queue/CircularQueue.h"
#include <chrono>
#include <cstdio>
#include <exception>
#include <future>
#include <stdexcept>

namespace nexora {
namespace {
constexpr int HealthMs = 350;

Result cancelled() {
    return Result::fail(ErrorCode::Cancelled, "Local chat cancelled.");
}
Result resourceFailure(const char* operation) {
    return Result::fail(ErrorCode::ResourceError, "Local chat could not continue. Restart the room.",
                        operation);
}

// Never unwind a callback through a native thread boundary, or turn an accepted enqueue
// into a reported rejection. Handlers are required to be non-throwing and non-blocking.
template<class Callback, class... Values>
void deliver(const Callback& fn, Values&&... values) noexcept {
    if (!fn) return;
    try {
        fn(std::forward<Values>(values)...);
    } catch (...) {
        std::fprintf(stderr, "Local chat callback failed. Check the session adapter.\n");
    }
}
}

void LocalChatSession::setCallbacks(Callbacks callbacks) {
    if (receiver_.joinable()) throw std::logic_error("Install local chat callbacks before startup");
    callbacks_ = std::move(callbacks);
}

Result LocalChatSession::hostRoom(std::string name, std::string room, CancelToken cancel) {
    return start(trim(name), std::move(room), UserRole::Host, cancel);
}

Result LocalChatSession::joinRoom(std::string name, std::string room, CancelToken cancel) {
    return start(trim(name), std::move(room), UserRole::Join, cancel);
}

Result LocalChatSession::start(std::string name, std::string room, UserRole role,
                               const CancelToken& cancel) {
    if (receiver_.joinable())
        return Result::fail(ErrorCode::InvalidInput, "Disconnect from the current room first.");
    if (auto r = validateUsername(name); !r) return r;
    if (auto r = validateRoomId(room); !r) return r;
    if (cancel && *cancel) return cancelled();
    deliver(callbacks_.onStatus, ConnectionStatus::Connecting);
    room_ = std::move(room);
    unsafe_ = false;
    Result result;
    try {
        stopping_ = std::make_shared<std::atomic_bool>(false);
        result = attach(name, role, cancel);
        if (result && cancel && *cancel) result = cancelled();
        if (result) {
            // Publish identity and connected status only after successful thread
            // creation. Hold the first drain until that publication is complete.
            UserInfo identity{getUserId(), name, role, true};
            std::promise<void> ready;
            receiver_ = std::thread([this, gate = ready.get_future()] {
                gate.wait();
                receiveLoop();
            });
            connected_ = true;
            deliver(callbacks_.onCurrentUser, std::move(identity));
            deliver(callbacks_.onStatus, ConnectionStatus::Connected);
            ready.set_value();
            return {};
        }
    } catch (...) {
        result = resourceFailure("local session startup");
    }
    disconnect(); // Includes rollback if a thread could not start after registration.
    deliver(callbacks_.onStatus, ConnectionStatus::Error);
    return result;
}

Result LocalChatSession::attach(const std::string& name, UserRole role, const CancelToken& cancel) {
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + milliseconds(TimeoutMs);
    const auto remaining = [deadline] {
        return static_cast<int>(ceil<milliseconds>(deadline - steady_clock::now()).count());
    };
    const bool host = role == UserRole::Host;
    const Identity self = ProcessManager::currentProcess();
    if (!self.creation) return resourceFailure("querying process identity");
    const auto key = ipcName(room_, "Lock");
    auto result = host ? lock_.create(key) : lock_.open(key);
    if (!result) return result;

    // A guest may arrive during initialization. Never inspect an unlocked header.
    // Probe outside the lock, then revalidate the snapshot on reacquisition.
    Peers peers{};
    if (!host) {
        {
            SemaphoreGuard guard(lock_, remaining(), cancel);
            if (!guard) return guard.result();
            if (auto r = memory_.open(room_); !r) return r;
            peers = ProcessManager::snapshotLocked(*memory_.getData());
        }
        ProcessManager::probe(peers);
    }
    Recipients recipients{}, removed{};
    {
        const auto budget = remaining();
        if (budget <= 0)
            return Result::fail(ErrorCode::Timeout, "The local room did not respond in time.");
        SemaphoreGuard guard(lock_, budget, cancel);
        if (!guard) return guard.result();
        if (cancel && *cancel) return cancelled();
        result = host ? memory_.create(room_) : memory_.validateMemoryLocked();
        if (!result) return result;
        auto& data = *memory_.getData();
        const bool changed = ProcessManager::removeInactiveProcesses(data, peers, removed);
        result = registry_.registerUser(data, name, role, self, room_, notifier_);
        if (result || changed) recipients = MessageNotifier::snapshotLocked(data);
    }
    cleanRemoved(removed);
    MessageNotifier::notifyUsers(room_, recipients);
    return result;
}

void LocalChatSession::cleanRemoved(const Recipients& removed) {
    // Only the participant that actually reaped an exited owner removes its POSIX names.
    for (const auto& key : removed) {
        if (!key.id) break;
        MessageNotifier::unlinkAbandoned(room_, key);
        if (key.id == 1) {
            SharedMemory::unlinkAbandoned(room_);
            Semaphore::unlinkAbandoned(ipcName(room_, "Lock"));
        }
    }
}

Result LocalChatSession::sendMessage(std::string text, uint64_t requestId) {
    if (!isConnected()) return localClosed();
    if (auto r = validateMessage(text); !r) return r;
    Recipients recipients{};
    Result result;
    {
        SemaphoreGuard guard(lock_, TimeoutMs, stopping_);
        result = guard ? memory_.validateMemoryLocked() : guard.result();
        if (result) {
            auto& data = *memory_.getData();
            result = CircularQueue(data).enqueue(getUserId(), text);
            if (result) recipients = MessageNotifier::snapshotLocked(data);
        }
    }
    if (!result) {
        if (result.code != ErrorCode::QueueFull && result.code != ErrorCode::Cancelled &&
            result.code != ErrorCode::RoomClosed) failSession(result);
        return result;
    }
    MessageNotifier::notifyUsers(room_, recipients);
    deliver(callbacks_.onSendResult, requestId, Result::success());
    return {};
}

Result LocalChatSession::drain(uint64_t& revision, bool checkProcesses) {
    Peers peers{};
    if (checkProcesses) {
        {
            SemaphoreGuard guard(lock_, TimeoutMs, stopping_);
            if (!guard) return guard.result();
            if (auto r = memory_.validateMemoryLocked(); !r) return r;
            peers = ProcessManager::snapshotLocked(*memory_.getData());
        }
        ProcessManager::probe(peers);
    }
    Recipients recipients{}, removed{};
    std::vector<Message> batch;
    UserList users;
    bool closed = false, publish = false;
    {
        SemaphoreGuard guard(lock_, TimeoutMs, stopping_);
        if (!guard) return guard.result();
        if (auto r = memory_.validateMemoryLocked(); !r) return r;
        auto& data = *memory_.getData();
        if (checkProcesses && ProcessManager::removeInactiveProcesses(data, peers, removed))
            recipients = MessageNotifier::snapshotLocked(data);
        closed = data.roomClosed;
        if (!closed && revision != data.revision) {
            users = ProcessManager::getActiveUsers(data);
            revision = data.revision;
            publish = true;
        }
        if (auto r = CircularQueue(data).readUnreadMessages(getUserId(), batch); !r) return r;
    }
    cleanRemoved(removed);
    MessageNotifier::notifyUsers(room_, recipients);
    if (publish) deliver(callbacks_.onUsers, std::move(users));
    for (auto& message : batch) deliver(callbacks_.onMessage, std::move(message));
    return closed ? localClosed() : Result::success();
}

void LocalChatSession::receiveLoop() {
    using namespace std::chrono;
    try {
        uint64_t revision = 0;
        auto nextCheck = steady_clock::now() + milliseconds(HealthMs);
        while (!*stopping_) {
            const auto now = steady_clock::now();
            const bool check = now >= nextCheck;
            if (check) nextCheck = now + milliseconds(HealthMs);
            if (auto r = drain(revision, check); !r) {
                if (r.code != ErrorCode::Cancelled) failSession(r);
                break;
            }
            // Stop wakes immediately. Timeouts drain even if a recipient event went missing.
            const auto wake = notifier_.waitForNotification(HealthMs);
            if (wake == Wake::Stop) break;
            if (wake == Wake::Failure) {
                failSession(resourceFailure("waiting for local notification"));
                break;
            }
        }
    } catch (...) {
        failSession(resourceFailure("local receiver"));
    }
}

void LocalChatSession::failSession(const Result& result) {
    if (result.code == ErrorCode::Timeout || result.code == ErrorCode::ProtocolError)
        unsafe_ = true;
    if (!connected_.exchange(false)) return;
    *stopping_ = true;
    notifier_.requestStop();
    deliver(callbacks_.onStatus, ConnectionStatus::Disconnected);
    deliver(callbacks_.onEnded, result);
}

void LocalChatSession::releaseResources() {
    notifier_.close();
    memory_.close();
    lock_.close();
    registry_ = {};
    stopping_.reset();
    room_.clear();
}

void LocalChatSession::disconnect() {
    if (room_.empty()) return;
    const bool wasConnected = connected_.exchange(false);
    if (wasConnected) deliver(callbacks_.onStatus, ConnectionStatus::Disconnecting);
    if (stopping_) *stopping_ = true;
    notifier_.requestStop();
    if (receiver_.joinable()) receiver_.join();
    // Never try to "repair" a timed-out lock by releasing a different process's acquire.
    if (!unsafe_ && getUserId() && memory_.isOpen()) {
        Recipients recipients{};
        Result result;
        try {
            SemaphoreGuard guard(lock_);
            result = guard ? memory_.validateMemoryLocked() : guard.result();
            if (result) {
                auto& data = *memory_.getData();
                registry_.unregisterUser(data);
                recipients = MessageNotifier::snapshotLocked(data);
            }
        } catch (...) {
            result = resourceFailure("unregistering local participant");
        }
        if (!result) deliver(callbacks_.onError, result);
        MessageNotifier::notifyUsers(room_, recipients);
    }
    releaseResources();
    if (wasConnected) deliver(callbacks_.onStatus, ConnectionStatus::Disconnected);
}
}
