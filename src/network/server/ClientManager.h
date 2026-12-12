#pragma once
#include "ClientConnection.h"
#include <map>

namespace nexora {
class ClientManager {
public:
    Result add(const ConnectionPtr&, const std::string& name, UserRole);
    bool remove(uint32_t id);
    ConnectionPtr find(uint32_t id) const;
    UserList getOnlineUsers() const;
    std::vector<ConnectionPtr> getConnectionsSnapshot() const;
    size_t count() const;
    void clear();
private:
    mutable std::mutex mutex_;
    std::map<uint32_t, ConnectionPtr> active_;
    uint32_t nextId_ = 1;
};
}
