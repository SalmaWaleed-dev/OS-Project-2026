#include "ClientHandler.h"
#include "network/server/TcpServer.h"
#include <iostream>

namespace nexora {
ClientHandler::~ClientHandler() { requestStop(); join(); }
void ClientHandler::start() {
    running_ = true;
    thread_ = std::thread(&ClientHandler::run, this);
}
void ClientHandler::requestStop() { connection_->requestStop(); }
void ClientHandler::join() { if (thread_.joinable()) thread_.join(); }

bool ClientHandler::receiveJoinRequest() {
    NetworkProtocol::Packet packet;
    auto r = NetworkProtocol::receivePacket(connection_->socket(), packet, net::after(), connection_->stopToken());
    if (!r || packet.type != MessageType::JoinRequest) {
        if (r) r = Result::fail(ErrorCode::ProtocolError, "Send a join request before chatting.");
        if (r.code != ErrorCode::ConnectionLost) connection_->send(NetworkProtocol::joinRejected(r));
        return false;
    }
    return server_.handleNewClient(connection_, packet);
}
void ClientHandler::receiveLoop() {
    // Let the server send ROOM_CLOSED before it interrupts the socket. A handler
    // finishing a broadcast must not disconnect early when the listener stops.
    while (!connection_->stopped()) {
        NetworkProtocol::Packet packet;
        auto r = NetworkProtocol::receivePacket(connection_->socket(), packet, net::Deadline::max(),
                                               connection_->stopToken());
        if (!r && r.code == ErrorCode::InvalidInput && packet.type == MessageType::ChatMessage &&
            !packet.message.messageId && packet.requestId) {
            if (!connection_->send(NetworkProtocol::error(r, packet.requestId))) return;
            continue;
        }
        if (!r || packet.type != MessageType::ChatMessage || packet.message.messageId) return;
        server_.handleClientMessage(connection_, packet);
    }
}
void ClientHandler::notifyServerOfDisconnect() {
    if (connection_->user.userId) server_.handleClientDisconnect(connection_);
}
void ClientHandler::run() noexcept {
    try {
        if (receiveJoinRequest()) receiveLoop();
    } catch (...) {
        std::cerr << "Nexora network handler failed while receiving a packet. Closing peer.\n";
    }
    requestStop();
    try {
        notifyServerOfDisconnect();
    } catch (...) {
        std::cerr << "Nexora registry cleanup failed. Closing room.\n";
        server_.running_ = false;
    }
    running_ = false;
}
}
