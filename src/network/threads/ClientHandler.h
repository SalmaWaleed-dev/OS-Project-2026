#pragma once
#include "network/server/ClientConnection.h"
#include <thread>

namespace nexora {
class TcpServer;
class ClientHandler {
public:
    ClientHandler(TcpServer& server, ConnectionPtr connection)
        : server_(server), connection_(std::move(connection)) {}
    ~ClientHandler();
    void start();
    void requestStop();
    void join();
    bool isRunning() const { return running_.load(); }
private:
    void run() noexcept;
    bool receiveJoinRequest();
    void receiveLoop();
    void notifyServerOfDisconnect();
    TcpServer& server_;
    ConnectionPtr connection_;
    std::atomic_bool running_{false};
    std::thread thread_;
};
}
