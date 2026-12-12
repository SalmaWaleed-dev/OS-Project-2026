#include "network/client/TcpClient.h"
#include "network/server/TcpServer.h"
#include <array>
#include <algorithm>
#include <condition_variable>
#include <future>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace nexora;
using namespace std::chrono_literals;
using Protocol = NetworkProtocol;
using Packet = Protocol::Packet;
constexpr char Loopback[] = "127.0.0.1";
#define CHECK(test) do { if (!(test)) throw std::runtime_error(std::string(__func__) + " line " + \
    std::to_string(__LINE__) + ", failed " #test); } while (false)

template<typename Predicate>
bool eventually(Predicate test) {
    auto end = net::after(3000);
    while (net::Clock::now() < end) {
        if (test()) return true;
        std::this_thread::sleep_for(10ms);
    }
    return test();
}

net::UniqueSocket connectRaw(int port) {
    net::UniqueSocket client(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    CHECK(client.get() != net::Invalid);
    CHECK(net::prepare(client.get()));
    CHECK(net::connectIPv4(client.get(), Loopback, port, net::after()));
    return client;
}
struct Listener {
    net::UniqueSocket listener{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
    int port = 0;
    Listener() {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        CHECK(listener.get() != net::Invalid);
        CHECK(net::prepare(listener.get()));
        CHECK(::bind(listener.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
        CHECK(::listen(listener.get(), 2) == 0);
        net::SocketLength len = sizeof(address);
        CHECK(::getsockname(listener.get(), reinterpret_cast<sockaddr*>(&address), &len) == 0);
        port = ntohs(address.sin_port);
    }
    net::UniqueSocket acceptPeer() {
        CHECK(net::wait(listener.get(), false, net::after()));
        net::UniqueSocket peer(::accept(listener.get(), nullptr, nullptr));
        CHECK(peer.get() != net::Invalid);
        CHECK(net::prepare(peer.get()));
        return peer;
    }
};
struct Pair {
    Listener server;
    net::UniqueSocket writer = connectRaw(server.port);
    net::UniqueSocket reader = server.acceptPeer();
};
std::string header(uint32_t n) {
    n = htonl(n);
    return {reinterpret_cast<const char*>(&n), sizeof(n)};
}
std::string frame(const std::string& text) { return header(static_cast<uint32_t>(text.size())) + text; }
void writeBytes(net::Socket s, const std::string& data) {
    CHECK(Protocol::sendAll(s, data.data(), data.size(), net::after()));
}

void schemas() {
    Packet decoded;
    std::string encoded;
    const Message maximum{UINT64_MAX, UINT32_MAX, "Mona", u8"مرحبا 🌈", INT64_MAX};
    CHECK(Protocol::encode(Protocol::chatMessage(maximum, UINT64_MAX), encoded));
    CHECK(Protocol::decode(encoded, decoded));
    CHECK(decoded.message.messageId == UINT64_MAX);
    CHECK(decoded.message.senderId == UINT32_MAX);
    CHECK(decoded.message.timestamp == INT64_MAX);
    CHECK(decoded.message.text == maximum.text);
    CHECK(decoded.requestId == UINT64_MAX);
    for (const auto& packet : {
        Protocol::joinRequest("Omar", "SECRET"), Protocol::joinAccepted({1, "Omar", UserRole::Host, true}),
        Protocol::joinRejected(Result::fail(ErrorCode::RoomFull, "Full")),
        Protocol::chatRequest(std::string(255, 'a'), UINT64_MAX),
        Protocol::userList({{3, "One", UserRole::Host}, {4, "Two", UserRole::Join}}),
        Protocol::disconnect(), Protocol::roomClosed(), Protocol::error(Result::fail(ErrorCode::InvalidInput, "Invalid"), 8)
    }) {
        CHECK(Protocol::encode(packet, encoded));
        CHECK(Protocol::decode(encoded, decoded));
        std::string reencoded;
        CHECK(Protocol::encode(decoded, reencoded));
        CHECK(encoded == reencoded);
    }
    for (const auto& invalid : {
        "x", "{}", "[]", "[[[[[[]]]]]]", R"({"type":"DISCONNECT","version":2})",
        R"({"version":1,"type":"JOIN_REQUEST","username":"bad\u0000name"})",
        R"({"type":"DISCONNECT","version":1,"version":1})",
        R"({"version":1,"type":"unknown"})", R"({"version":1.0,"type":"DISCONNECT"})",
        R"({"version":1,"type":"JOIN_REQUEST","username":"A","role":"host"})",
        R"({"version":1,"type":"CHAT_MESSAGE","text":"A","senderName":"spoof","requestId":1})",
        R"({"version":1,"type":"CHAT_MESSAGE","text":"A","requestId":-1})",
        R"({"version":1,"type":"CHAT_MESSAGE","text":"A","requestId":18446744073709551616})",
        R"({"version":1,"type":"JOIN_ACCEPTED","username":"A","role":"host","userId":4294967296})",
        R"({"version":1,"type":"USER_LIST","users":[{"id":1,"username":"u","role":"join"}]})",
        R"({"version":1,"type":"USER_LIST","users":[{"id":1,"username":"u","role":"host"},{"id":1,"username":"v","role":"join"}]})"
    }) CHECK(!Protocol::decode(invalid, decoded));
    CHECK(!Protocol::validate(Protocol::chatRequest(std::string(256, 'a'), 1)));
    CHECK(!Protocol::validate(Protocol::chatRequest("\t ", 1)));
    std::cout << "PASS strict schemas and 64-bit round trips\n";
}

void framing() {
    Packet p;
    const auto bytes = frame(R"({"version":1,"type":"DISCONNECT"})");
    {
        Pair pair;
        auto sending = std::async(std::launch::async, [&] {
            for (size_t offset : {size_t(0), size_t(2), size_t(4)}) {
                writeBytes(pair.writer.get(), bytes.substr(offset, 2));
                std::this_thread::sleep_for(15ms);
            }
            writeBytes(pair.writer.get(), bytes.substr(6) + bytes + bytes);
        });
        for (int i = 0; i < 3; ++i) {
            CHECK(Protocol::receivePacket(pair.reader.get(), p, net::after()));
            CHECK(p.type == MessageType::Disconnect);
        }
        sending.get();
    }
    for (uint32_t length : {0u, 65537u, UINT32_MAX}) {
        Pair pair;
        writeBytes(pair.writer.get(), header(length));
        CHECK(Protocol::receivePacket(pair.reader.get(), p, net::after()).code == ErrorCode::ProtocolError);
    }
    for (size_t length : {2u, 12u}) {
        Pair pair;
        writeBytes(pair.writer.get(), bytes.substr(0, length));
        pair.writer.reset();
        CHECK(Protocol::receivePacket(pair.reader.get(), p, net::after()).code == ErrorCode::ConnectionLost);
    }
    {
        Pair pair;
        writeBytes(pair.writer.get(), bytes.substr(0, 5));
        CHECK(Protocol::receivePacket(pair.reader.get(), p, net::after(75)).code == ErrorCode::Timeout);
    }
    {
        Pair pair;
        const int small = 4096;
        CHECK(setsockopt(pair.writer.get(), SOL_SOCKET, SO_SNDBUF,
                         reinterpret_cast<const char*>(&small), sizeof(small)) == 0);
        std::string payload(256 * 1024, 'P');
        auto sending = std::async(std::launch::async, [&] { writeBytes(pair.writer.get(), payload); });
        std::string received(payload.size(), '?');
        CHECK(Protocol::receiveAll(pair.reader.get(), received.data(), received.size(), net::after()));
        sending.get();
        CHECK(received == payload);
        // Stop reading. The sender must stop at its deadline instead of blocking the server.
        payload.assign(16 * 1024 * 1024, 'X');
        const auto start = net::Clock::now();
        CHECK(Protocol::sendAll(pair.writer.get(), payload.data(), payload.size(), net::after(200)).code
              == ErrorCode::Timeout);
        CHECK(net::Clock::now() - start < 2s);
    }
    std::cout << "PASS fragmented and coalesced frames, EOF, limits, short writes and stalled reader\n";
}

struct Participant {
    std::mutex mutex;
    std::condition_variable updated;
    UserList users;
    std::vector<Message> messages;
    std::set<uint64_t> accepted;
    bool unexpectedResult = false;
    ErrorCode reason = ErrorCode::None;
    TcpClient client;
    Participant() {
        Callbacks cb;
        cb.onUsers = [this](UserList value) {
            std::lock_guard<std::mutex> lock(mutex);
            users = std::move(value);
            updated.notify_all();
        };
        cb.onMessage = [this](Message m) {
            std::lock_guard<std::mutex> lock(mutex);
            messages.push_back(std::move(m));
            updated.notify_all();
        };
        cb.onSendResult = [this](uint64_t id, Result result) {
            std::lock_guard<std::mutex> lock(mutex);
            if (!result || !accepted.insert(id).second) unexpectedResult = true;
            updated.notify_all();
        };
        cb.onEnded = [this](Result r) {
            std::lock_guard<std::mutex> lock(mutex);
            reason = r.code;
            updated.notify_all();
        };
        client.setCallbacks(std::move(cb));
    }
    template<typename Predicate> void waitFor(Predicate test) {
        std::unique_lock<std::mutex> lock(mutex);
        CHECK(updated.wait_for(lock, 5s, test));
    }
    void waitUsers(size_t n) { waitFor([&] { return users.size() == n; }); }
    void waitMessages(size_t n) { waitFor([&] { return messages.size() >= n; }); }
    void waitClosed() { waitFor([&] { return reason != ErrorCode::None; }); }
};

void sessions() {
    TcpServer server;
    Participant host, one, two;
    TcpClient other;
    CHECK(!server.start(0));
    CHECK(!server.start(65536));
    CHECK(server.startEphemeral());
    const auto port = server.getPort();
    CHECK(port > 0);
    TcpServer second;
    CHECK(second.start(port).code == ErrorCode::PortInUse);
    CHECK(!other.connectToServer("999.1.2.3", port, "One"));
    CHECK(other.connectToServer(Loopback, port, "One").code == ErrorCode::RoomNotFound);
    CHECK(other.connectToServer(Loopback, port, "Spoof", "false").code == ErrorCode::ProtocolError);
    const auto token = server.hostToken();
    CHECK(!token.empty());
    CHECK(host.client.connectToServer(Loopback, port, "Host", token));
    CHECK(server.hostToken().empty());
    CHECK(other.connectToServer(Loopback, port, "Spoof", token).code == ErrorCode::ProtocolError);
    auto duplicateA = std::async(std::launch::async,
        [&] { return one.client.connectToServer(Loopback, port, "  Same "); });
    auto duplicateB = std::async(std::launch::async,
        [&] { return two.client.connectToServer(Loopback, port, "Same"); });
    auto a = duplicateA.get(), b = duplicateB.get();
    CHECK((a && b.code == ErrorCode::DuplicateUsername) || (b && a.code == ErrorCode::DuplicateUsername));
    CHECK((a ? two : one).client.connectToServer(Loopback, port, "same"));
    host.waitUsers(3);
    one.waitUsers(3);
    two.waitUsers(3);
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        CHECK(host.users[0].role == UserRole::Host && host.users[0].username == "Host");
        CHECK(host.users[1].role == UserRole::Join && host.users[1].username == "Same");
        CHECK(host.users[2].role == UserRole::Join && host.users[2].username == "same");
    }
    CHECK(!one.client.sendMessage("  ", 1));
    constexpr size_t Sends = 20;
    std::vector<std::future<void>> writers;
    for (Participant* member : {&host, &one, &two}) {
        writers.emplace_back(std::async(std::launch::async, [member] {
            for (size_t i = 1; i <= Sends; ++i)
                CHECK(member->client.sendMessage(u8"مرحبا 🎉 " + std::to_string(i), i));
        }));
    }
    for (auto& writer : writers) writer.get();
    std::vector<Message> order;
    for (Participant* member : {&host, &one, &two}) {
        member->waitMessages(3 * Sends);
        std::lock_guard<std::mutex> lock(member->mutex);
        CHECK(member->messages.size() == 3 * Sends);
        CHECK(member->accepted.size() == Sends && !member->unexpectedResult);
        if (order.empty()) order = member->messages;
        size_t own = 0;
        for (size_t i = 0; i < order.size(); ++i) {
            const auto& m = member->messages[i];
            CHECK(m.messageId == i + 1 && m.timestamp > 0);
            CHECK(m.senderId == order[i].senderId && m.senderName == order[i].senderName && m.text == order[i].text);
            if (m.senderId == member->client.getClientId()) ++own;
        }
        CHECK(own == Sends);
    }
    std::cout << "PASS exclusive listener, host token, simultaneous duplicates, three senders, 60 ordered echoes per client\n";
    {
        auto raw = connectRaw(port);
        CHECK(Protocol::sendPacket(raw.get(), Protocol::joinRequest("Unexpected")));
        Packet p;
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()) && p.type == MessageType::JoinAccepted);
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()) && p.type == MessageType::UserList);
        host.waitUsers(4);
        writeBytes(raw.get(), frame(R"({"version":1,"type":"CHAT_MESSAGE","text":"  ","requestId":5})"));
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()) && p.type == MessageType::Error);
        CHECK(p.requestId == 5 && p.error.code == ErrorCode::InvalidInput);
        // Close TCP without sending a DISCONNECT packet.
    }
    host.waitUsers(3);
    {
        auto raw = connectRaw(port);
        Packet p;
        CHECK(Protocol::sendPacket(raw.get(), Protocol::joinRequest("Spoofed")));
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()) && p.type == MessageType::JoinAccepted);
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()) && p.type == MessageType::UserList);
        host.waitUsers(4);
        const Message spoof{61, host.client.getClientId(), "Host", "forgery", 12};
        CHECK(Protocol::sendPacket(raw.get(), Protocol::chatMessage(spoof, 1)));
        CHECK(Protocol::receivePacket(raw.get(), p, net::after()).code == ErrorCode::ConnectionLost);
    }
    host.waitUsers(3);
    std::array<TcpClient, MaxUsers - 3> additional;
    int index = 0;
    for (auto& client : additional) CHECK(client.connectToServer(Loopback, port, "G" + std::to_string(index++)));
    CHECK(server.getClientCount() == MaxUsers);
    host.waitUsers(MaxUsers);
    CHECK(other.connectToServer(Loopback, port, "Extra").code == ErrorCode::RoomFull);
    const auto before = net::Clock::now();
    one.client.disconnect();
    CHECK(net::Clock::now() - before < 2s);
    host.waitUsers(MaxUsers - 1);
    CHECK(two.client.sendMessage("Still here", 100));
    host.waitMessages(3 * Sends + 1);
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        CHECK(host.messages.back().text == "Still here" && host.messages.back().messageId == 61);
    }
    server.stop();
    host.waitClosed();
    two.waitClosed();
    CHECK(host.reason == ErrorCode::RoomClosed && two.reason == ErrorCode::RoomClosed);
    CHECK(server.getClientCount() == 0 && !server.isRunning());
    CHECK(!other.connectToServer(Loopback, port, "NoServer"));
    for (auto& client : additional) CHECK(eventually([&] { return !client.isConnected(); }));
    std::cout << "PASS invalid send, forged identity rejected, abrupt close, capacity, guest leave, server stop and refusal\n";
    for (int round = 0; round < 5; ++round) {
        CHECK(server.startEphemeral());
        CHECK(host.client.connectToServer(Loopback, server.getPort(), "Host", server.hostToken()));
        CHECK(other.connectToServer(Loopback, server.getPort(), "Other"));
        host.client.disconnect();
        CHECK(eventually([&] { return !server.isRunning() && !other.isConnected(); }));
        server.stop();
    }
    std::cout << "PASS five restarts with host-triggered room closure\n";
}

void stalledMember() {
    TcpServer server;
    Participant host;
    CHECK(server.startEphemeral());
    CHECK(host.client.connectToServer(Loopback, server.getPort(), "Host", server.hostToken()));

    // Set the receive window before connect. Only read the guest's admission
    // packets, then leave its socket open without draining any broadcasts.
    net::UniqueSocket guest(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    CHECK(guest.get() != net::Invalid);
    const int window = 2048;
    CHECK(setsockopt(guest.get(), SOL_SOCKET, SO_RCVBUF,
                     reinterpret_cast<const char*>(&window), sizeof(window)) == 0);
    CHECK(net::prepare(guest.get()));
    CHECK(net::connectIPv4(guest.get(), Loopback, server.getPort(), net::after()));
    CHECK(Protocol::sendPacket(guest.get(), Protocol::joinRequest("Paused")));
    Packet p;
    CHECK(Protocol::receivePacket(guest.get(), p, net::after()) && p.type == MessageType::JoinAccepted);
    CHECK(Protocol::receivePacket(guest.get(), p, net::after()) && p.type == MessageType::UserList);
    host.waitUsers(2);

    // JSON escapes make each valid message large on the wire. Batches keep
    // pending requests bounded while allowing for different OS socket buffers.
    const std::string text = "x" + std::string(MaxMessageBytes - 1, '\x01');
    const auto deadline = net::after(12000);
    size_t sent = 0;
    while (server.getClientCount() == 2 && sent < 8192 && net::Clock::now() < deadline) {
        for (int i = 0; i < 128; ++i) CHECK(host.client.sendMessage(text, ++sent));
        host.waitMessages(sent);
    }
    CHECK(eventually([&] { return server.getClientCount() == 1; }));
    host.waitUsers(1);
    CHECK(host.client.sendMessage("Still connected", ++sent));
    host.waitMessages(sent);
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        CHECK(host.users.front().userId == host.client.getClientId());
        CHECK(host.messages.back().text == "Still connected");
        CHECK(host.accepted.size() == sent && !host.unexpectedResult);
    }
    std::cout << "PASS admitted stalled reader evicted, host usable after " << sent << " sends\n";
}

void cancellationAndTimeout() {
    Listener stalled;
    TcpClient client;
    auto cancel = std::make_shared<std::atomic_bool>(false);
    auto pending = std::async(std::launch::async, [&] {
        return client.connectToServer(Loopback, stalled.port, "Guest", "", cancel);
    });
    auto peer = stalled.acceptPeer();
    Packet p;
    CHECK(Protocol::receivePacket(peer.get(), p, net::after()));
    cancel->store(true);
    CHECK(pending.wait_for(1s) == std::future_status::ready);
    CHECK(pending.get().code == ErrorCode::Cancelled);
    CHECK(!client.isConnected());
    auto mismatched = std::async(std::launch::async, [&] {
        return client.connectToServer(Loopback, stalled.port, "Guest");
    });
    peer.reset(stalled.acceptPeer().release());
    CHECK(Protocol::receivePacket(peer.get(), p, net::after()));
    CHECK(Protocol::sendPacket(peer.get(), Protocol::joinAccepted({1, "Guest", UserRole::Host, true})));
    CHECK(mismatched.get().code == ErrorCode::ProtocolError);
    TcpServer server;
    CHECK(server.startEphemeral());
    auto idle = connectRaw(server.getPort());
    auto partial = connectRaw(server.getPort());
    writeBytes(partial.get(), header(90) + "{");
    Participant host;
    CHECK(host.client.connectToServer(Loopback, server.getPort(), "Idle", server.hostToken()));
    for (const auto s : {idle.get(), partial.get()}) {
        CHECK(Protocol::receivePacket(s, p, net::after(8000)));
        CHECK(p.type == MessageType::JoinRejected && p.error.code == ErrorCode::Timeout);
    }
    CHECK(host.client.sendMessage("Idle connection retained", 1));
    host.waitMessages(1);
    auto unregistered = connectRaw(server.getPort());
    std::this_thread::sleep_for(100ms);
    const auto before = net::Clock::now();
    server.stop();
    CHECK(net::Clock::now() - before < 2s);
    std::cout << "PASS cancellation, identity verification, handshake deadlines, idle receive and bounded shutdown\n";
}
}
int main() {
    try {
        nexora::WinsockRuntime runtime;
        CHECK(runtime.status());
        schemas();
        framing();
        sessions();
        stalledMember();
        cancellationAndTimeout();
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
