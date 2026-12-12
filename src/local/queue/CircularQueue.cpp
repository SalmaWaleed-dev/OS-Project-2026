#include "CircularQueue.h"
#include "local/IpcNames.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>

namespace nexora {
uint64_t CircularQueue::getMinimumReadIdLocked() const {
    uint64_t minimum = data_.queue.nextMessageId - 1;
    for (const auto& u : data_.users)
        if (u.active) minimum = std::min(minimum, u.lastReadMessageId);
    return minimum;
}

void CircularQueue::reclaimConsumedMessagesLocked() {
    auto& q = data_.queue;
    const auto minimum = getMinimumReadIdLocked();
    while (!isEmpty() && q.messages[q.head].messageId <= minimum) {
        q.messages[q.head] = {};
        q.head = nextIndex(q.head);
        --q.count;
    }
}

Result CircularQueue::enqueue(uint32_t userId, const std::string& text) {
    if (auto r = validateMessage(text); !r) return r;
    if (data_.roomClosed) return localClosed();
    auto& q = data_.queue;
    if (q.nextMessageId == std::numeric_limits<uint64_t>::max())
        return Result::fail(ErrorCode::ResourceError, "Message IDs exhausted. Start a new room.");
    for (const auto& u : data_.users) {
        if (!u.active || u.userId != userId) continue;
        reclaimConsumedMessagesLocked();
        if (isFull())
            return Result::fail(ErrorCode::QueueFull, "A reader is behind. Please retry in a moment.");
        SharedMessage m{};
        m.messageId = q.nextMessageId++;
        m.senderId = userId;
        std::memcpy(m.senderName, u.username, sizeof(u.username));
        std::memcpy(m.text, text.data(), text.size());
        using namespace std::chrono;
        m.timestamp = duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
        q.messages[q.tail] = m;
        q.tail = nextIndex(q.tail);
        ++q.count;
        return {};
    }
    return localClosed();
}

Result CircularQueue::readUnreadMessages(uint32_t userId, std::vector<Message>& batch) {
    const auto& q = data_.queue;
    for (auto& u : data_.users) {
        if (!u.active || u.userId != userId) continue;
        std::vector<Message> copy;
        copy.reserve(static_cast<size_t>(q.nextMessageId - 1 - u.lastReadMessageId));
        for (uint32_t i = q.head, n = q.count; n; --n, i = nextIndex(i)) {
            const auto& m = q.messages[i];
            if (m.messageId > u.lastReadMessageId)
                copy.push_back({m.messageId, m.senderId, m.senderName, m.text, m.timestamp});
        }
        // Only advance a cursor after the entire batch is safely owned by this process.
        batch = std::move(copy);
        u.lastReadMessageId = q.nextMessageId - 1;
        reclaimConsumedMessagesLocked();
        return {};
    }
    return localClosed();
}
}
