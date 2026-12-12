#pragma once
#include "local/synchronization/MessageNotifier.h"
#include "common/UserInfo.h"

namespace nexora {
struct Identity {
    uint32_t pid{};
    uint64_t creation{};
};
struct Peer {
    EventKey key;
    Identity process;
    bool dead{};
};
using Peers = std::array<Peer, MaxUsers>;

// All registry operations using a SharedData reference require the caller's semaphore guard.
class ProcessManager {
public:
    static Identity currentProcess();
    static Peers snapshotLocked(const SharedData& data);
    static void probe(Peers& snapshot); // May perform OS queries. Call outside the lock.
    static bool removeInactiveProcesses(SharedData& data, const Peers& snapshot,
                                        Recipients& removed);
    Result registerUser(SharedData& data, const std::string& username, UserRole role,
                        Identity process, const std::string& roomId, MessageNotifier& notifier);
    void unregisterUser(SharedData& data) const;
    static bool usernameExists(const SharedData& data, const std::string& username);
    static uint32_t getActiveUserCount(const SharedData& data) { return data.activeUsers; }
    static UserList getActiveUsers(const SharedData& data);
    uint32_t getCurrentUserId() const { return id_; }
    int getCurrentUserSlot() const { return slot_; }
private:
    static void removeLocked(SharedData& data, SharedUser& user);
    uint32_t id_ = 0, generation_ = 0;
    int slot_ = -1;
};
}
