#include "ClientManager.h"

namespace nexora {
Result ClientManager::add(const ConnectionPtr& connection, const std::string& name, UserRole role) {
    if (auto r = validateUsername(name); !r) return r;
    const std::string normalized = trim(name);
    std::lock_guard<std::mutex> lock(mutex_);
    if ((role == UserRole::Join && active_.empty()) || (role == UserRole::Host && !active_.empty()))
        return Result::fail(ErrorCode::RoomNotFound, "The host is not ready. Try again shortly.");
    for (const auto& entry : active_)
        if (entry.second->user.username == normalized)
            return Result::fail(ErrorCode::DuplicateUsername, "That username is in use. Choose another.");
    if (active_.size() >= MaxUsers) return Result::fail(ErrorCode::RoomFull, "This room is full.");
    if (nextId_ == 0) return Result::fail(ErrorCode::ResourceError, "No more user IDs. Restart the room.");
    connection->user = {nextId_++, normalized, role, true};
    active_.emplace(connection->user.userId, connection);
    return {};
}
bool ClientManager::remove(uint32_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_.erase(id) != 0;
}
ConnectionPtr ClientManager::find(uint32_t id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = active_.find(id);
    return it == active_.end() ? nullptr : it->second;
}
UserList ClientManager::getOnlineUsers() const {
    UserList users;
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : active_) users.push_back(entry.second->user);
    return users;
}
std::vector<ConnectionPtr> ClientManager::getConnectionsSnapshot() const {
    std::vector<ConnectionPtr> snapshot;
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : active_) snapshot.push_back(entry.second);
    return snapshot;
}
size_t ClientManager::count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_.size();
}
void ClientManager::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    active_.clear();
    nextId_ = 1;
}
}
