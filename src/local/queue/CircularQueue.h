#pragma once
#include "local/memory/SharedData.h"
#include "common/Message.h"
#include <vector>

namespace nexora {
// A non-owning view valid only inside a semaphore guard, after validation.
class CircularQueue {
public:
    explicit CircularQueue(SharedData& data) : data_(data) {}
    Result enqueue(uint32_t userId, const std::string& text);
    Result readUnreadMessages(uint32_t userId, std::vector<Message>& batch);
    bool isEmpty() const { return size() == 0; }
    bool isFull() const { return size() == QueueCapacity; }
    uint32_t size() const { return data_.queue.count; }
    void reclaimConsumedMessages() { reclaimConsumedMessagesLocked(); }
private:
    static uint32_t nextIndex(uint32_t i) { return (i + 1) % QueueCapacity; }
    uint64_t getMinimumReadIdLocked() const;
    void reclaimConsumedMessagesLocked();
    SharedData& data_;
};
}
