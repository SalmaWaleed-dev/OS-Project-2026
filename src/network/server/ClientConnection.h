#pragma once
#include "network/protocol/NetworkProtocol.h"
#include <mutex>

namespace nexora {
// The handler and registry snapshots share the socket. Shutdown can wake an
// in-progress receive, but close waits for the final shared_ptr to disappear.
class ClientConnection {
public:
    ClientConnection(net::UniqueSocket socket, bool loopback)
        : socket_(std::move(socket)), loopback_(loopback) {}
    net::Socket socket() const { return socket_.get(); }
    bool loopback() const { return loopback_; }
    bool stopped() const { return stopped_->load(); }
    const CancelToken& stopToken() const { return stopped_; }
    void requestStop() {
        if (!stopped_->exchange(true)) net::interrupt(socket());
    }
    bool send(const NetworkProtocol::Packet& packet, int timeoutMs = 400) {
        std::lock_guard<std::mutex> lock(write_);
        if (stopped()) return false;
        if (NetworkProtocol::sendPacket(socket(), packet, net::after(timeoutMs))) return true;
        // A failed send might already have emitted part of a frame.
        requestStop();
        return false;
    }
    UserInfo user; // Assigned exactly once by the registry before publication.
private:
    net::UniqueSocket socket_;
    const bool loopback_;
    const CancelToken stopped_ = std::make_shared<std::atomic_bool>(false);
    std::mutex write_;
};
using ConnectionPtr = std::shared_ptr<ClientConnection>;
} // namespace nexora
