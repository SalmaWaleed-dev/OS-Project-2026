#include "ProcessManager.h"
#include "local/IpcNames.h"
#include "local/queue/CircularQueue.h"
#include <cstring>
#include <limits>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fstream>
#include <sstream>
#include <unistd.h>
#endif

namespace nexora {
namespace {
#ifdef _WIN32
uint64_t creation(HANDLE process) {
    FILETIME born{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(process, &born, &exited, &kernel, &user)) return 0;
    return (static_cast<uint64_t>(born.dwHighDateTime) << 32) | born.dwLowDateTime;
}

bool exited(Identity p) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, p.pid);
    if (!process) return GetLastError() == ERROR_INVALID_PARAMETER;
    const auto born = creation(process);
    const bool gone = (born && born != p.creation) || WaitForSingleObject(process, 0) == WAIT_OBJECT_0;
    CloseHandle(process);
    return gone;
}
#else
uint64_t creation(uint32_t pid, bool& zombie) {
    std::ifstream input("/proc/" + std::to_string(pid) + "/stat");
    std::string line;
    if (!std::getline(input, line)) return 0;
    // The command name can itself contain spaces and parentheses.
    auto last = line.rfind(')');
    if (last == std::string::npos) return 0;
    std::istringstream fields(line.substr(last + 1));
    char state{};
    fields >> state;
    zombie = state == 'Z' || state == 'X';
    std::string skip;
    for (int field = 4; field < 22; ++field) fields >> skip;
    uint64_t ticks = 0;
    fields >> ticks;
    return ticks;
}

bool exited(Identity p) {
    if (p.pid > static_cast<uint32_t>(std::numeric_limits<pid_t>::max())) return false;
    if (kill(static_cast<pid_t>(p.pid), 0) < 0) return errno == ESRCH;
    bool zombie = false;
    const auto born = creation(p.pid, zombie);
    return zombie || (born && born != p.creation);
}
#endif
}

Identity ProcessManager::currentProcess() {
#ifdef _WIN32
    return {GetCurrentProcessId(), creation(GetCurrentProcess())};
#else
    bool zombie = false;
    const auto pid = static_cast<uint32_t>(getpid());
    return {pid, creation(pid, zombie)};
#endif
}

Peers ProcessManager::snapshotLocked(const SharedData& d) {
    Peers peers{};
    for (int i = 0; i < MaxUsers; ++i) {
        const auto& u = d.users[i];
        if (u.active)
            peers[i] = {{u.userId, u.generation}, {u.processId, u.processCreationTime}, false};
    }
    return peers;
}

void ProcessManager::probe(Peers& peers) {
    for (auto& p : peers)
        if (p.key.id) p.dead = exited(p.process);
}

bool ProcessManager::removeInactiveProcesses(SharedData& d, const Peers& peers,
                                              Recipients& removed) {
    size_t n = 0;
    for (int i = 0; i < MaxUsers; ++i) {
        const auto& p = peers[i];
        auto& u = d.users[i];
        // A new occupant might have taken this slot during the health probe.
        if (p.dead && u.active && u.userId == p.key.id && u.generation == p.key.generation &&
            u.processId == p.process.pid && u.processCreationTime == p.process.creation) {
            removed[n++] = p.key;
            removeLocked(d, u);
        }
    }
    return n != 0;
}

bool ProcessManager::usernameExists(const SharedData& data, const std::string& username) {
    for (const auto& u : data.users)
        if (u.active && username == u.username) return true;
    return false;
}

Result ProcessManager::registerUser(SharedData& d, const std::string& name, UserRole role,
                                    Identity process, const std::string& roomId,
                                    MessageNotifier& notifier) {
    if (auto r = validateUsername(name); !r) return r;
    if (name.size() > MaxUsernameBytes || trim(name) != name || !process.pid || !process.creation)
        return Result::fail(ErrorCode::InvalidInput, "Invalid local process or username.");
    const bool host = role == UserRole::Host;
    if (d.roomClosed) return localClosed();
    if (host ? (d.initialized || d.activeUsers || d.hostProcessId) : !d.initialized)
        return Result::fail(ErrorCode::InvalidInput, "Only the creator can register as host.");
    if (usernameExists(d, name))
        return Result::fail(ErrorCode::DuplicateUsername, "That username is in use. Choose another.");
    if (d.activeUsers >= MaxUsers)
        return Result::fail(ErrorCode::RoomFull, "This local room already has ten users.");
    for (int i = 0; i < MaxUsers; ++i) {
        auto& slot = d.users[i];
        if (slot.active || slot.generation == UINT32_MAX || d.nextUserId == UINT32_MAX) continue;
        SharedUser u{};
        u.userId = d.nextUserId;
        u.generation = slot.generation + 1;
        u.processId = process.pid;
        u.processCreationTime = process.creation;
        u.lastReadMessageId = d.queue.nextMessageId - 1;
        u.isHost = host;
        std::memcpy(u.username, name.data(), name.size());
        auto r = notifier.createUserEvent(roomId, u.userId, u.generation);
        if (!r) return r;
        slot_ = i;
        id_ = u.userId;
        generation_ = u.generation;
        u.active = 1;
        slot = u;
        if (host) d.hostProcessId = u.processId;
        ++d.nextUserId;
        ++d.activeUsers;
        ++d.revision;
        if (host) d.initialized = 1;
        return {};
    }
    return Result::fail(ErrorCode::ResourceError, "Local user IDs exhausted. Start a new room.");
}

void ProcessManager::removeLocked(SharedData& d, SharedUser& u) {
    if (u.isHost) d.roomClosed = 1;
    const uint32_t generation = u.generation;
    u = {};
    u.generation = generation;
    --d.activeUsers;
    ++d.revision;
    CircularQueue(d).reclaimConsumedMessages();
}

void ProcessManager::unregisterUser(SharedData& d) const {
    if (slot_ < 0) return;
    auto& u = d.users[slot_];
    if (u.active && u.userId == id_ && u.generation == generation_) removeLocked(d, u);
}

UserList ProcessManager::getActiveUsers(const SharedData& d) {
    UserList list;
    list.reserve(d.activeUsers);
    for (const auto& u : d.users)
        if (u.active)
            list.push_back({u.userId, u.username, u.isHost ? UserRole::Host : UserRole::Join, true});
    return list;
}
}
