#include "NetworkProtocol.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cstring>
#include <set>

namespace nexora {
namespace {
using Json = nlohmann::json;
using Type = MessageType;
using Packet = NetworkProtocol::Packet;
using Code = ErrorCode;
constexpr std::pair<Code, const char*> codes[] = {
    {Code::InvalidInput,"InvalidInput"}, {Code::Timeout,"Timeout"}, {Code::RoomFull,"RoomFull"},
    {Code::RoomNotFound,"RoomNotFound"}, {Code::DuplicateUsername,"DuplicateUsername"},
    {Code::QueueFull,"QueueFull"}, {Code::PortInUse,"PortInUse"}, {Code::ConnectionLost,"ConnectionLost"},
    {Code::ProtocolError,"ProtocolError"}, {Code::RoomClosed,"RoomClosed"},
    {Code::ResourceError,"ResourceError"}, {Code::Cancelled,"Cancelled"}
};
const char* codeName(Code code) {
    for (const auto& entry : codes) if (entry.first == code) return entry.second;
    return nullptr;
}
Result protocolError(const char* detail = "Packet schema mismatch") {
    return Result::fail(Code::ProtocolError, "Received an invalid Nexora packet.", detail);
}
bool validName(const std::string& s) {
    return validateUsername(s) && s == trim(s);
}
bool validRole(UserRole role) { return role == UserRole::Host || role == UserRole::Join; }
const char* roleName(UserRole role) { return role == UserRole::Host ? "host" : "join"; }

// Type-check before converting. nlohmann's primitive conversions alone can truncate integers.
struct BadPacket {};
void require(bool condition) { if (!condition) throw BadPacket{}; }
uint64_t number(const Json& j, uint64_t maximum = UINT64_MAX) {
    require(j.is_number_unsigned());
    const auto n = j.get<uint64_t>();
    require(n > 0 && n <= maximum);
    return n;
}
std::string stringField(const Json& j) {
    require(j.is_string());
    const auto& s = j.get_ref<const std::string&>();
    require(s.find('\0') == std::string::npos);
    return s;
}
UserInfo userField(const Json& j, const char* id) {
    const auto role = stringField(j.at("role"));
    require(role == "host" || role == "join");
    return {static_cast<uint32_t>(number(j.at(id), UINT32_MAX)), stringField(j.at("username")),
            role == "host" ? UserRole::Host : UserRole::Join, true};
}

void parseFields(const Json& j, Packet& p) {
    require(j.is_object() && number(j.at("version")) == ProtocolVersion);
    const auto type = stringField(j.at("type"));
    size_t expected = 2;
    if (type == "JOIN_REQUEST") {
        p.type = Type::JoinRequest;
        p.user.username = stringField(j.at("username"));
        ++expected;
        if (j.contains("hostToken")) {
            p.hostToken = stringField(j.at("hostToken"));
            require(!p.hostToken.empty());
            ++expected;
        }
    } else if (type == "JOIN_ACCEPTED") {
        p.type = Type::JoinAccepted;
        p.user = userField(j, "userId");
        expected += 3;
    } else if (type == "JOIN_REJECTED" || type == "ERROR") {
        p.type = type == "ERROR" ? Type::Error : Type::JoinRejected;
        const auto code = stringField(j.at("code"));
        for (const auto& entry : codes) if (entry.second == code) p.error.code = entry.first;
        p.error.message = stringField(j.at("message"));
        expected += 2;
        if (p.type == Type::Error && j.contains("requestId")) {
            p.requestId = number(j.at("requestId"));
            ++expected;
        }
    } else if (type == "CHAT_MESSAGE") {
        p.type = Type::ChatMessage;
        p.message.text = stringField(j.at("text"));
        ++expected;
        if (j.contains("requestId")) {
            p.requestId = number(j.at("requestId"));
            ++expected;
        }
        if (j.contains("messageId")) {
            p.message.messageId = number(j.at("messageId"));
            p.message.senderId = static_cast<uint32_t>(number(j.at("senderId"), UINT32_MAX));
            p.message.senderName = stringField(j.at("senderName"));
            p.message.timestamp = static_cast<int64_t>(number(j.at("timestamp"), INT64_MAX));
            expected += 4;
        }
    } else if (type == "USER_LIST") {
        p.type = Type::UserList;
        const auto& users = j.at("users");
        require(users.is_array() && users.size() <= MaxUsers);
        for (const auto& entry : users) {
            require(entry.is_object() && entry.size() == 3);
            p.users.push_back(userField(entry, "id"));
        }
        ++expected;
    } else if (type == "DISCONNECT") {
        p.type = Type::Disconnect;
    } else if (type == "ROOM_CLOSED") {
        p.type = Type::RoomClosed;
        p.error = Result::fail(Code::RoomClosed, stringField(j.at("reason")));
        ++expected;
    } else {
        throw BadPacket{};
    }
    require(j.size() == expected);
}
} // namespace

Packet NetworkProtocol::joinRequest(std::string name, std::string token) {
    Packet p;
    p.type = Type::JoinRequest;
    p.user.username = std::move(name);
    p.hostToken = std::move(token);
    return p;
}
Packet NetworkProtocol::joinAccepted(UserInfo user) {
    Packet p;
    p.type = Type::JoinAccepted;
    p.user = std::move(user);
    return p;
}
Packet NetworkProtocol::joinRejected(Result error) {
    Packet p;
    p.type = Type::JoinRejected;
    p.error = std::move(error);
    return p;
}
Packet NetworkProtocol::chatRequest(std::string text, uint64_t id) {
    Message message;
    message.text = std::move(text);
    return chatMessage(std::move(message), id);
}
Packet NetworkProtocol::chatMessage(Message message, uint64_t id) {
    Packet p;
    p.type = Type::ChatMessage;
    p.message = std::move(message);
    p.requestId = id;
    return p;
}
Packet NetworkProtocol::userList(UserList users) {
    Packet p;
    p.type = Type::UserList;
    p.users = std::move(users);
    return p;
}
Packet NetworkProtocol::disconnect() {
    Packet p;
    p.type = Type::Disconnect;
    return p;
}
Packet NetworkProtocol::roomClosed() {
    Packet p;
    p.type = Type::RoomClosed;
    p.error = Result::fail(Code::RoomClosed, "The host closed the room.");
    return p;
}
Packet NetworkProtocol::error(Result reason, uint64_t id) {
    Packet p;
    p.type = Type::Error;
    p.error = std::move(reason);
    p.requestId = id;
    return p;
}

Result NetworkProtocol::validate(const Packet& p) {
    switch (p.type) {
    case Type::JoinRequest:
        if (p.hostToken.size() > 128 || p.hostToken.find('\0') != std::string::npos ||
            !validUtf8(p.hostToken)) return protocolError();
        return validateUsername(p.user.username);
    case Type::JoinAccepted:
        if (!p.user.userId || !validName(p.user.username) || !validRole(p.user.role)) return protocolError();
        break;
    case Type::UserList: {
        std::set<uint32_t> ids;
        std::set<std::string> names;
        int hosts = 0;
        if (p.users.size() > MaxUsers) return protocolError();
        for (const auto& user : p.users) {
            if (!user.userId || !validName(user.username) || !validRole(user.role) ||
                !ids.insert(user.userId).second || !names.insert(user.username).second) return protocolError();
            if (user.role == UserRole::Host) ++hosts;
        }
        if (hosts != 1) return protocolError();
        break;
    }
    case Type::ChatMessage:
        if (p.message.messageId) {
            if (!p.message.senderId || !validName(p.message.senderName) || p.message.timestamp <= 0 ||
                !validateMessage(p.message.text)) return protocolError();
        } else {
            if (!p.requestId || p.message.senderId || !p.message.senderName.empty() || p.message.timestamp)
                return protocolError();
            return validateMessage(p.message.text);
        }
        break;
    case Type::JoinRejected:
    case Type::Error:
    case Type::RoomClosed:
        if (!codeName(p.error.code) || !validateMessage(p.error.message)) return protocolError();
        break;
    case Type::Disconnect: break;
    default: return protocolError();
    }
    return {};
}

Result NetworkProtocol::encode(const Packet& p, std::string& payload) {
    if (auto r = validate(p); !r) return r;
    Json j{{"version", ProtocolVersion}};
    switch (p.type) {
    case Type::JoinRequest:
        j["type"] = "JOIN_REQUEST";
        j["username"] = p.user.username;
        if (!p.hostToken.empty()) j["hostToken"] = p.hostToken;
        break;
    case Type::JoinAccepted:
        j["type"] = "JOIN_ACCEPTED";
        j["userId"] = p.user.userId;
        j["username"] = p.user.username;
        j["role"] = roleName(p.user.role);
        break;
    case Type::UserList:
        j["type"] = "USER_LIST";
        j["users"] = Json::array();
        for (const auto& user : p.users)
            j["users"].push_back({{"id", user.userId}, {"username", user.username}, {"role", roleName(user.role)}});
        break;
    case Type::ChatMessage:
        j["type"] = "CHAT_MESSAGE";
        j["text"] = p.message.text;
        if (p.requestId) j["requestId"] = p.requestId;
        if (p.message.messageId) {
            j["messageId"] = p.message.messageId;
            j["senderId"] = p.message.senderId;
            j["senderName"] = p.message.senderName;
            j["timestamp"] = p.message.timestamp;
        }
        break;
    case Type::Error:
    case Type::JoinRejected:
        j["type"] = p.type == Type::Error ? "ERROR" : "JOIN_REJECTED";
        j["code"] = codeName(p.error.code);
        j["message"] = p.error.message;
        if (p.requestId && p.type == Type::Error) j["requestId"] = p.requestId;
        break;
    case Type::Disconnect: j["type"] = "DISCONNECT"; break;
    case Type::RoomClosed:
        j["type"] = "ROOM_CLOSED";
        j["reason"] = p.error.message;
        break;
    default: return protocolError();
    }
    payload = j.dump();
    return payload.size() <= MaxPayload ? Result{} : protocolError();
}

Result NetworkProtocol::decode(const std::string& payload, Packet& p) {
    p = {};
    if (payload.empty() || payload.size() > MaxPayload || payload.find('\0') != std::string::npos)
        return protocolError("Invalid payload length or embedded NUL");
    try {
        // Bound nesting during parsing and reject duplicate keys instead of accepting the last value.
        std::array<std::set<std::string>, 5> keys;
        const auto j = Json::parse(payload, [&](int depth, Json::parse_event_t event, Json& value) {
            require(depth >= 0 && depth < 4);
            if (event == Json::parse_event_t::object_start) keys[depth + 1].clear();
            if (event == Json::parse_event_t::key) require(keys[depth].insert(value.get<std::string>()).second);
            return true;
        });
        parseFields(j, p);
        return validate(p);
    } catch (const Json::exception&) {
        return protocolError("Invalid JSON");
    } catch (const BadPacket&) {
        return protocolError();
    }
}

Result NetworkProtocol::sendAll(net::Socket s, const char* data, size_t size, net::Deadline deadline,
                                const CancelToken& cancel) {
    while (size) {
        if (auto r = net::wait(s, true, deadline, cancel); !r) return r;
#ifdef _WIN32
        constexpr int flags = 0;
#else
        constexpr int flags = MSG_NOSIGNAL;
#endif
        const auto n = ::send(s, data, static_cast<int>(std::min<size_t>(size, MaxPayload)), flags);
        if (n == net::Failed) {
            const int e = net::lastError();
            if (net::retryable(e)) continue;
            return net::failure("send", e);
        }
        if (!n) return Result::fail(Code::ConnectionLost, "The peer stopped receiving.");
        data += n;
        size -= static_cast<size_t>(n);
    }
    return {};
}
Result NetworkProtocol::receiveAll(net::Socket s, char* data, size_t size, net::Deadline deadline,
                                   const CancelToken& cancel) {
    while (size) {
        if (auto r = net::wait(s, false, deadline, cancel); !r) return r;
        const auto n = ::recv(s, data, static_cast<int>(std::min<size_t>(size, MaxPayload)), 0);
        if (n == net::Failed) {
            const int e = net::lastError();
            if (net::retryable(e)) continue;
            return net::failure("receive", e);
        }
        if (!n) return Result::fail(Code::ConnectionLost, "The connection was closed.");
        data += n;
        size -= static_cast<size_t>(n);
    }
    return {};
}
Result NetworkProtocol::sendPacket(net::Socket s, const Packet& p, net::Deadline deadline, const CancelToken& cancel) {
    std::string payload;
    if (auto r = encode(p, payload); !r) return r;
    const uint32_t header = htonl(static_cast<uint32_t>(payload.size()));
    payload.insert(0, reinterpret_cast<const char*>(&header), sizeof(header));
    return sendAll(s, payload.data(), payload.size(), deadline, cancel);
}
Result NetworkProtocol::receivePacket(net::Socket s, Packet& p, net::Deadline deadline, const CancelToken& cancel) {
    if (deadline == net::Deadline::max()) {
        if (auto r = net::wait(s, false, deadline, cancel); !r) return r;
        deadline = net::after();
    }
    uint32_t header{};
    if (auto r = receiveAll(s, reinterpret_cast<char*>(&header), sizeof(header), deadline, cancel); !r) return r;
    const uint32_t length = ntohl(header);
    if (!length || length > MaxPayload) return protocolError("Frame length outside limits");
    std::string payload(length, '\0');
    if (auto r = receiveAll(s, payload.data(), payload.size(), deadline, cancel); !r) return r;
    return decode(payload, p);
}
} // namespace nexora
