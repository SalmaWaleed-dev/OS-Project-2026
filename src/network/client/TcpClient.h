#pragma once
#include "network/threads/ReceiverThread.h"
#include <map>
#include <mutex>

namespace nexora {
// One owner serializes lifecycle commands. Install callbacks before connecting.
// Signal CancelToken from any thread to interrupt a pending connect/handshake.
class TcpClient {
public:
    ~TcpClient();
    void setCallbacks(Callbacks callbacks) { callbacks_ = std::move(callbacks); }
    Result connectToServer(std::string ip, int port, std::string username,
                           std::string hostToken = {}, CancelToken cancel = {});
    Result sendMessage(std::string text, uint64_t requestId = 0);
    void disconnect();
    bool isConnected() const { return status_ == ConnectionStatus::Connected; }
    uint32_t getClientId() const { return clientId_.load(); }
    ConnectionStatus getStatus() const { return status_.load(); }
private:
    Result open(const std::string& ip, int port, const std::string& name, const std::string& token,
                const CancelToken& cancel);
    Result handlePacket(NetworkProtocol::Packet);
    void ended(Result);
    void setStatus(ConnectionStatus);
    void resolve(uint64_t id, const Result&);

    WinsockRuntime runtime_;
    net::UniqueSocket socket_;
    Callbacks callbacks_;
    std::atomic<ConnectionStatus> status_{ConnectionStatus::Disconnected};
    std::atomic_uint32_t clientId_{0};
    UserInfo me_;
    UserList users_; // Receiver only, until joined.
    uint64_t lastMessageId_ = 0;
    uint64_t autoId_ = 0;
    std::mutex write_;
    std::mutex pendingMutex_;
    std::map<uint64_t, std::string> pending_;
    ReceiverThread receiver_;
};
}
