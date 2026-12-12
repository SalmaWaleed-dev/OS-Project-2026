#pragma once
#include "common/Constants.h"
#include <type_traits>

namespace nexora {
// V1 ABI. All fields use native little endian. Padding is explicit and zeroed.
inline constexpr uint32_t SharedMagic = 0x4152584E; // NXRA
struct SharedMessage {
    uint64_t messageId;
    uint32_t senderId;
    char senderName[MaxUsernameBytes + 1];
    char text[MaxMessageBytes + 1];
    uint8_t reserved[2];
    int64_t timestamp;
};

struct SharedUser {
    uint32_t userId, processId;
    uint64_t processCreationTime, lastReadMessageId;
    uint32_t generation;
    uint8_t active, isHost;
    char username[MaxUsernameBytes + 1];
};

struct SharedQueueData {
    uint32_t head, tail, count, reserved;
    uint64_t nextMessageId;
    SharedMessage messages[QueueCapacity];
};

struct SharedData {
    uint32_t magic, version, layoutSize, hostProcessId, nextUserId, activeUsers;
    uint8_t initialized, roomClosed;
    uint8_t reserved[6];
    uint64_t revision;
    SharedUser users[MaxUsers];
    SharedQueueData queue;
};

static_assert(std::is_standard_layout_v<SharedData> && std::is_trivially_copyable_v<SharedData>);
static_assert(sizeof(SharedMessage) == 328 && offsetof(SharedMessage, senderName) == 12 &&
              offsetof(SharedMessage, text) == 62 && offsetof(SharedMessage, timestamp) == 320);
static_assert(sizeof(SharedUser) == 80 && offsetof(SharedUser, username) == 30 &&
              offsetof(SharedUser, lastReadMessageId) == 16);
static_assert(sizeof(SharedQueueData) == 32824 && offsetof(SharedQueueData, messages) == 24);
static_assert(sizeof(SharedData) == 33664 && offsetof(SharedData, revision) == 32 &&
              offsetof(SharedData, users) == 40 && offsetof(SharedData, queue) == 840);
}
