#include "ReceiverThread.h"
#include <iostream>

namespace nexora {
ReceiverThread::~ReceiverThread() { requestStop(); join(); }
void ReceiverThread::start(net::Socket socket, OnPacket onPacket, OnDisconnect onDisconnect) {
    socket_ = socket;
    *stop_ = false;
    running_ = true;
    thread_ = std::thread([this, consume = std::move(onPacket), ended = std::move(onDisconnect)] {
        Result r;
        try {
            while (running_) {
                NetworkProtocol::Packet p;
                r = NetworkProtocol::receivePacket(socket_, p, net::Deadline::max(), stop_);
                if (!r || !running_) break;
                r = consume(std::move(p));
                if (!r) break;
            }
        } catch (...) {
            r = Result::fail(ErrorCode::ResourceError, "Could not process a received packet.", "Receiver exception");
        }
        if (running_.exchange(false)) {
            net::interrupt(socket_);
            try {
                ended(std::move(r));
            } catch (...) {
                std::cerr << "Nexora network disconnect callback failed.\n";
            }
        }
    });
}
void ReceiverThread::requestStop() {
    if (running_.exchange(false)) {
        *stop_ = true;
        net::interrupt(socket_);
    }
}
void ReceiverThread::join() {
    if (thread_.joinable()) thread_.join();
    socket_ = net::Invalid;
}
}
