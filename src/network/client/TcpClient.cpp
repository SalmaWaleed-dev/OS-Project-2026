#include "TcpClient.h"
#include <algorithm>
#include <iostream>

namespace nexora {
namespace {
using Protocol = NetworkProtocol;
Result invalidPacket() {
    return Result::fail(ErrorCode::ProtocolError, "The server sent an unexpected packet.");
}
}
TcpClient::~TcpClient() {
    try { disconnect(); }
    catch (...) { std::cerr << "Nexora network client cleanup exception.\n"; }
}
void TcpClient::setStatus(ConnectionStatus value) {
    status_ = value;
    if (callbacks_.onStatus) callbacks_.onStatus(value);
}
Result TcpClient::connectToServer(std::string ip, int port, std::string username, std::string hostToken,
                                  CancelToken cancel) {
    if (isConnected()) return Result::fail(ErrorCode::InvalidInput, "Already connected to a room.");
    disconnect();
    if (auto r = validateIPv4(ip); !r) return r;
    if (auto r = validatePort(port); !r) return r;
    if (auto r = validateUsername(username); !r) return r;
    if (!runtime_.status()) return runtime_.status();
    setStatus(ConnectionStatus::Connecting);
    Result r;
    try {
        r = open(ip, port, trim(username), hostToken, cancel);
        if (r && cancel && cancel->load()) r = Result::fail(ErrorCode::Cancelled, "Connection cancelled.");
        if (r) {
            clientId_ = me_.userId;
            if (callbacks_.onCurrentUser) callbacks_.onCurrentUser(me_);
            setStatus(ConnectionStatus::Connected);
            receiver_.start(socket_.get(),
                [this](Protocol::Packet p) { return handlePacket(std::move(p)); },
                [this](Result reason) { ended(std::move(reason)); });
            return {};
        }
    } catch (...) {
        r = Result::fail(ErrorCode::ResourceError, "Unable to start the TCP client.", "Client startup exception");
    }
    receiver_.requestStop();
    receiver_.join();
    socket_.reset();
    clientId_ = 0;
    setStatus(r.code == ErrorCode::Cancelled ? ConnectionStatus::Disconnected : ConnectionStatus::Error);
    return r;
}
Result TcpClient::open(const std::string& ip, int port, const std::string& name,
                       const std::string& token, const CancelToken& cancel) {
    const auto deadline = net::after();
    socket_.reset(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    const auto s = socket_.get();
    if (s == net::Invalid) return net::failure("socket", net::lastError());
    if (auto r = net::prepare(s); !r) return r;
    if (auto r = net::connectIPv4(s, ip, port, deadline, cancel); !r) return r;
    if (auto r = Protocol::sendPacket(s, Protocol::joinRequest(name, token), deadline, cancel); !r) return r;
    Protocol::Packet reply;
    if (auto r = Protocol::receivePacket(s, reply, deadline, cancel); !r) return r;
    if (reply.type == MessageType::JoinRejected) return reply.error;
    if (reply.type != MessageType::JoinAccepted || reply.user.username != name ||
        reply.user.role != (token.empty() ? UserRole::Join : UserRole::Host)) return invalidPacket();
    me_ = reply.user;
    return {};
}

Result TcpClient::sendMessage(std::string text, uint64_t id) {
    if (auto r = validateMessage(text); !r) return r;
    std::lock_guard<std::mutex> lock(write_);
    if (!isConnected()) return Result::fail(ErrorCode::ConnectionLost, "You are disconnected.");
    if (id == 0) id = ++autoId_;
    {
        std::lock_guard<std::mutex> guard(pendingMutex_);
        if (!id || pending_.size() >= 256 || !pending_.emplace(id, text).second)
            return Result::fail(ErrorCode::InvalidInput, "Wait for the previous send to finish.");
    }
    auto r = Protocol::sendPacket(socket_.get(), Protocol::chatRequest(std::move(text), id));
    if (!r) {
        net::interrupt(socket_.get());
        std::lock_guard<std::mutex> guard(pendingMutex_);
        pending_.erase(id);
    }
    return r;
}
void TcpClient::resolve(uint64_t id, const Result& result) {
    {
        std::lock_guard<std::mutex> guard(pendingMutex_);
        if (!pending_.erase(id)) return;
    }
    if (callbacks_.onSendResult) callbacks_.onSendResult(id, result);
}
Result TcpClient::handlePacket(Protocol::Packet p) {
    if (!isConnected()) return Result::fail(ErrorCode::Cancelled, "Disconnecting.");
    switch (p.type) {
    case MessageType::UserList: {
        const auto self = std::find_if(p.users.begin(), p.users.end(), [this](const UserInfo& u) {
            return u.userId == me_.userId && u.username == me_.username && u.role == me_.role;
        });
        if (self == p.users.end()) return invalidPacket();
        users_ = std::move(p.users);
        if (callbacks_.onUsers) callbacks_.onUsers(users_);
        return {};
    }
    case MessageType::ChatMessage: {
        const auto& message = p.message;
        const auto sender = std::find_if(users_.begin(), users_.end(), [&](const UserInfo& u) {
            return u.userId == message.senderId && u.username == message.senderName;
        });
        if (sender == users_.end() || message.messageId <= lastMessageId_) return invalidPacket();
        lastMessageId_ = message.messageId;
        if (message.senderId == me_.userId) {
            {
                std::lock_guard<std::mutex> lock(pendingMutex_);
                const auto it = pending_.find(p.requestId);
                if (it == pending_.end() || it->second != message.text) return invalidPacket();
            }
            resolve(p.requestId, Result{});
        }
        if (callbacks_.onMessage) callbacks_.onMessage(std::move(p.message));
        return {};
    }
    case MessageType::Error:
        if (p.requestId) resolve(p.requestId, p.error);
        else if (callbacks_.onError) callbacks_.onError(p.error);
        return {};
    case MessageType::RoomClosed: return p.error;
    default: return invalidPacket();
    }
}
void TcpClient::ended(Result reason) {
    auto expected = ConnectionStatus::Connected;
    if (!status_.compare_exchange_strong(expected, ConnectionStatus::Error)) return;
    if (callbacks_.onStatus) callbacks_.onStatus(ConnectionStatus::Error);
    if (callbacks_.onEnded) callbacks_.onEnded(std::move(reason));
}
void TcpClient::disconnect() {
    auto previous = status_.exchange(ConnectionStatus::Disconnecting);
    if (previous == ConnectionStatus::Disconnected) {
        status_ = ConnectionStatus::Disconnected;
        return;
    }
    if (previous == ConnectionStatus::Connected && callbacks_.onStatus)
        callbacks_.onStatus(ConnectionStatus::Disconnecting);
    {
        std::lock_guard<std::mutex> lock(write_);
        if (previous == ConnectionStatus::Connected)
            Protocol::sendPacket(socket_.get(), Protocol::disconnect(), net::after(100));
        receiver_.requestStop();
    }
    receiver_.join();
    socket_.reset();
    users_.clear();
    pending_.clear();
    lastMessageId_ = 0;
    clientId_ = 0;
    setStatus(ConnectionStatus::Disconnected);
}
}
