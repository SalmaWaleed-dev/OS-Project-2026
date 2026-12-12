#pragma once
#include "network/protocol/NetworkProtocol.h"
#include <thread>

namespace nexora {
// Borrows the client's socket until join(). The owning worker is the only joiner.
class ReceiverThread {
public:
    using OnPacket = std::function<Result(NetworkProtocol::Packet)>;
    using OnDisconnect = std::function<void(Result)>;
    ~ReceiverThread();
    void start(net::Socket socket, OnPacket onPacket, OnDisconnect onDisconnect);
    void requestStop();
    void join();
    bool isRunning() const { return running_.load(); }
private:
    net::Socket socket_ = net::Invalid;
    // Some Winsock providers keep select() asleep after a concurrent shutdown.
    // A cancellation token also bounds that wait during teardown.
    const CancelToken stop_ = std::make_shared<std::atomic_bool>(false);
    std::atomic_bool running_{false};
    std::thread thread_;
};
}
