#pragma once
#include "SharedData.h"

namespace nexora {
// External lock required for creation, open, validation and all accesses to *getData().
class SharedMemory {
public:
    SharedMemory() = default;
    ~SharedMemory() { close(); }
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;
    Result create(const std::string& roomId);
    Result open(const std::string& roomId);
    SharedData* getData() const { return data_; }
    bool isOpen() const { return data_ != nullptr; }
    bool isHost() const { return owner_; }
    Result validateMemoryLocked() const;
    void close();
    static void unlinkAbandoned(const std::string& roomId);
private:
    Result mapMemory(const std::string& roomId, bool create);
    void initializeMemoryLocked();
    SharedData* data_ = nullptr;
    bool owner_ = false;
#ifdef _WIN32
    void* mapping_ = nullptr;
#else
    std::string name_;
#endif
};
}
