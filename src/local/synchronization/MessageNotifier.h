#pragma once
#include "local/memory/SharedData.h"
#include <array>
#include <atomic>

namespace nexora {
struct EventKey {
    uint32_t id{}, generation{};
};
using Recipients = std::array<EventKey, MaxUsers>;
enum class Wake { Notification, HealthCheck, Stop, Failure };

class MessageNotifier {
public:
    MessageNotifier() = default;
    ~MessageNotifier() { close(); }
    MessageNotifier(const MessageNotifier&) = delete;
    MessageNotifier& operator=(const MessageNotifier&) = delete;

    Result createUserEvent(const std::string& roomId, uint32_t id, uint32_t generation);
    static Recipients snapshotLocked(const SharedData& data);
    static bool notifyUser(const std::string& roomId, EventKey key);
    static void notifyUsers(const std::string& roomId, const Recipients& users) noexcept;
    static void unlinkAbandoned(const std::string& roomId, EventKey key);
    Wake waitForNotification(int timeoutMs);
    void requestStop();
    void close();
private:
    void* event_ = nullptr;
#ifdef _WIN32
    void* stopEvent_ = nullptr;
#else
    std::string name_;
    std::atomic_bool stopping_{false};
#endif
};
}
