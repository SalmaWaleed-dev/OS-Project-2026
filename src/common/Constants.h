#pragma once
#include "Result.h"
#include <cstdint>
#include <cstddef>
namespace nexora {
inline constexpr int DefaultPort=5050, MaxUsers=10, QueueCapacity=100, ProtocolVersion=1,
                     TimeoutMs=5000, MaxUsernameBytes=49, MaxMessageBytes=255, MaxPayload=65536;
std::string trim(const std::string& value);
bool validUtf8(const std::string& value);
Result validateUsername(const std::string& name);
Result validateMessage(const std::string& text);
Result validatePort(int port);
Result validateIPv4(const std::string& ip);
Result validateRoomId(const std::string& id);
std::string generateRoomId();
}
