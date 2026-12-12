#include "TcpServer.h"
#include <algorithm>
#include <ctime>
#include <iostream>

namespace nexora {
namespace {
constexpr size_t MaxHandlers = 2 * MaxUsers; // Includes unregistered handshakes.
}
TcpServer::~TcpServer() { stop(); }
Result TcpServer::start(int port) {
    if (auto r = validatePort(port); !r) return r;
    return startImpl(port);
}
Result TcpServer::startEphemeral() { return startImpl(0); }
Result TcpServer::startImpl(int port) {
    if (running_) return Result::fail(ErrorCode::PortInUse, "The server is already running.");
    stop(); // Join a previous automatically closed room.
    if (!runtime_.status()) return runtime_.status();
    try {
        auto r = createSocket();
        if (r) r = bindSocket(port);
        if (r) r = listenForConnections();
        if (!r) {
            stop();
            return r;
        }
        hostToken_ = generateRoomId() + generateRoomId();
        if (hostToken_.empty()) {
            stop();
            return Result::fail(ErrorCode::ResourceError, "Unable to create a secure host token.");
        }
        nextMessageId_ = 1;
        running_ = true;
        acceptThread_ = std::thread(&TcpServer::acceptClients, this);
        return {};
    } catch (...) {
        stop();
        return Result::fail(ErrorCode::ResourceError, "Unable to start the server.", "Server startup exception");
    }
}
Result TcpServer::createSocket() {
    listener_.reset(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (listener_.get() == net::Invalid) return net::failure("socket", net::lastError());
    if (auto r = net::prepare(listener_.get()); !r) return r;
    const int enable = 1;
#ifdef _WIN32
    const int option = SO_EXCLUSIVEADDRUSE;
#else
    // Allows a quick restart after TIME_WAIT. SO_REUSEPORT is never enabled.
    const int option = SO_REUSEADDR;
#endif
    if (setsockopt(listener_.get(), SOL_SOCKET, option, reinterpret_cast<const char*>(&enable), sizeof(enable))
        == net::Failed) return net::failure("listener option", net::lastError());
    return {};
}
Result TcpServer::bindSocket(int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(listener_.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == net::Failed) {
        const int error = net::lastError();
#ifdef _WIN32
        const bool occupied = error == WSAEADDRINUSE || error == WSAEACCES;
#else
        const bool occupied = error == EADDRINUSE;
#endif
        return Result::fail(occupied ? ErrorCode::PortInUse : ErrorCode::ResourceError,
                            "Port unavailable. Choose another port.", "bind error " + std::to_string(error));
    }
    net::SocketLength len = sizeof(addr);
    if (getsockname(listener_.get(), reinterpret_cast<sockaddr*>(&addr), &len) == net::Failed)
        return net::failure("getsockname", net::lastError());
    port_ = ntohs(addr.sin_port);
    return {};
}
Result TcpServer::listenForConnections() {
    if (::listen(listener_.get(), static_cast<int>(MaxHandlers)) == net::Failed)
        return net::failure("listen", net::lastError());
    return {};
}
std::string TcpServer::hostToken() const {
    std::lock_guard<std::mutex> lock(order_);
    return hostToken_;
}
void TcpServer::stop() {
    running_ = false;
    if (acceptThread_.joinable()) acceptThread_.join();
    listener_.reset();
    hostToken_.clear();
    port_ = 0;
}

void TcpServer::acceptClients() noexcept {
    try {
        while (running_) {
            handlers_.erase(std::remove_if(handlers_.begin(), handlers_.end(),
                [](const auto& handler) { return !handler->isRunning(); }), handlers_.end());
            const auto ready = net::wait(listener_.get(), false, net::after(60));
            if (!ready && ready.code == ErrorCode::Timeout) continue;
            if (!ready) {
                std::cerr << "Nexora listener failed: " << ready.detail << '\n';
                break;
            }
            if (!running_) break;
            sockaddr_in peer{};
            net::SocketLength size = sizeof(peer);
            net::UniqueSocket socket(::accept(listener_.get(), reinterpret_cast<sockaddr*>(&peer), &size));
            if (socket.get() == net::Invalid) {
                const int error = net::lastError();
                if (net::retryable(error)) continue;
#ifdef _WIN32
                if (error == WSAECONNRESET) continue;
#else
                if (error == ECONNABORTED) continue;
#endif
                std::cerr << "Nexora accept failed, socket error " << error << '\n';
                break;
            }
            if (handlers_.size() >= MaxHandlers || !net::prepare(socket.get())) continue;
            auto connection = std::make_shared<ClientConnection>(std::move(socket),
                ntohl(peer.sin_addr.s_addr) == INADDR_LOOPBACK);
            handlers_.push_back(std::make_unique<ClientHandler>(*this, connection));
            handlers_.back()->start();
        }
    } catch (...) {
        std::cerr << "Nexora could not allocate a connection handler. Closing room.\n";
    }
    running_ = false;
    listener_.reset();
    closeAllConnections();
    port_ = 0;
}

bool TcpServer::handleNewClient(const ConnectionPtr& connection, const Packet& request) {
    std::lock_guard<std::mutex> lock(order_);
    if (!running_) return false;
    const bool host = !request.hostToken.empty();
    if (host && (!connection->loopback() || hostToken_.empty() || hostToken_ != request.hostToken)) {
        connection->send(NetworkProtocol::joinRejected(Result::fail(ErrorCode::ProtocolError, "Invalid host identity.")));
        return false;
    }
    const auto r = clients_.add(connection, request.user.username, host ? UserRole::Host : UserRole::Join);
    if (!r) {
        connection->send(NetworkProtocol::joinRejected(r));
        return false;
    }
    if (!connection->send(NetworkProtocol::joinAccepted(connection->user))) {
        clients_.remove(connection->user.userId);
        return false;
    }
    if (host) hostToken_.clear();
    broadcastUserList(); // No chat may overtake acceptance or the first membership snapshot.
    return true;
}
void TcpServer::handleClientMessage(const ConnectionPtr& connection, const Packet& packet) {
    const auto result = broadcastMessage(connection->user.userId, packet.message.text, packet.requestId);
    if (!result && running_) connection->send(NetworkProtocol::error(result, packet.requestId));
}
Result TcpServer::broadcastMessage(uint32_t senderId, const std::string& text, uint64_t requestId) {
    if (auto r = validateMessage(text); !r) return r;
    std::lock_guard<std::mutex> lock(order_);
    auto sender = clients_.find(senderId);
    if (!running_ || !sender || sender->stopped()) return Result::fail(ErrorCode::RoomClosed, "Room closed.");
    if (!nextMessageId_) return Result::fail(ErrorCode::ResourceError, "Message IDs exhausted. Restart this room.");
    Message message{nextMessageId_++, senderId, sender->user.username, text, std::time(nullptr)};
    broadcastLocked(NetworkProtocol::chatMessage(std::move(message), requestId));
    return {};
}
void TcpServer::handleClientDisconnect(const ConnectionPtr& connection) {
    std::lock_guard<std::mutex> lock(order_);
    if (!clients_.remove(connection->user.userId)) return;
    if (connection->user.role == UserRole::Host) running_ = false;
    else if (running_) broadcastUserList();
}
void TcpServer::broadcastUserList() {
    broadcastLocked(NetworkProtocol::userList(clients_.getOnlineUsers()));
}
void TcpServer::broadcastLocked(const Packet& packet) {
    // Order lock only. Each slow recipient is evicted on its first failed bounded send.
    for (const auto& client : clients_.getConnectionsSnapshot()) {
        client->send(packet);
    }
}
void TcpServer::closeAllConnections() noexcept {
    try {
        std::lock_guard<std::mutex> lock(order_);
        const auto packet = NetworkProtocol::roomClosed();
        for (const auto& client : clients_.getConnectionsSnapshot()) client->send(packet, 80);
    } catch (...) {
        std::cerr << "Nexora could not deliver room closure. Closing connections.\n";
    }
    for (auto& handler : handlers_) handler->requestStop();
    for (auto& handler : handlers_) handler->join();
    handlers_.clear();
    clients_.clear();
}
}
