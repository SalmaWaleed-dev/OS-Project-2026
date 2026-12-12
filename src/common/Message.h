#pragma once
#include "ChatTypes.h"
#include <cstdint>
#include <string>
namespace nexora {
struct Message {
    uint64_t messageId{};
    uint32_t senderId{};
    std::string senderName, text;
    int64_t timestamp{};
    MessageType type = MessageType::ChatMessage;
};
}
