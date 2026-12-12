#pragma once
#include "ClientManager.h"
#include "network/threads/ClientHandler.h"

namespace nexora {
class TcpServer {
public:
    ~TcpServer();
    Result start(int port);
    Result startEphemeral(); // Test harnesses can request an OS-assigned port.
    void stop();
    bool isRunning() const { return running_.load(); }
    int getPort() const { return port_.load(); }
    std::string hostToken() const;
    size_t getClientCount() const { return clients_.count(); }
    UserList getOnlineUsers() const { return clients_.getOnlineUsers(); }
    Result broadcastMessage(uint32_t senderId, const std::string& text, uint64_t requestId);
private:
    friend class ClientHandler;
    using Packet = NetworkProtocol::Packet;
    Result startImpl(int port);
    Result createSocket();
    Result bindSocket(int port);
    Result listenForConnections();
    void acceptClients() noexcept;
    bool handleNewClient(const ConnectionPtr&, const Packet&);
    void handleClientMessage(const ConnectionPtr&, const Packet&);
    void handleClientDisconnect(const ConnectionPtr&);
    void broadcastUserList();
    void broadcastLocked(const Packet&);
    void closeAllConnections() noexcept;

    WinsockRuntime runtime_;
    net::UniqueSocket listener_;
    std::thread acceptThread_;
    std::atomic_bool running_{false};
    std::atomic_int port_{0};
    std::vector<std::unique_ptr<ClientHandler>> handlers_; // accept thread only
    ClientManager clients_;
    mutable std::mutex order_; // registry operations / writes follow this lock, never the reverse
    std::string hostToken_;
    uint64_t nextMessageId_ = 1;
};
}
