#pragma once
#include "network/WinsockRuntime.h"
namespace nexora {
class NetworkProtocol {
public:
    struct Packet {
        MessageType type = MessageType::Error;
        UserInfo user;
        std::string hostToken;
        Message message;
        uint64_t requestId{};
        UserList users;
        Result error;
    };
    static Packet joinRequest(std::string name, std::string token = {});
    static Packet joinAccepted(UserInfo user);
    static Packet joinRejected(Result error);
    static Packet chatRequest(std::string text, uint64_t id);
    static Packet chatMessage(Message message, uint64_t id);
    static Packet userList(UserList users);
    static Packet disconnect();
    static Packet roomClosed();
    static Packet error(Result reason, uint64_t id);

    static Result validate(const Packet&);
    static Result encode(const Packet&, std::string& payload);
    static Result decode(const std::string& payload, Packet&);
    static Result sendPacket(net::Socket s, const Packet&, net::Deadline deadline = net::after(),
                             const CancelToken& cancel = {});
    // Infinite deadline applies only to the idle wait for the first byte.
    static Result receivePacket(net::Socket s, Packet&, net::Deadline deadline = net::Deadline::max(),
                                const CancelToken& cancel = {});
    static Result sendAll(net::Socket s, const char* data, size_t size, net::Deadline deadline,
                          const CancelToken& cancel = {});
    static Result receiveAll(net::Socket s, char* data, size_t size, net::Deadline deadline,
                             const CancelToken& cancel = {});
};
} // namespace nexora
