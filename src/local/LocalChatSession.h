#pragma once
#include "memory/ProcessManager.h"
#include "memory/SharedMemory.h"
#include "synchronization/Semaphore.h"
#include <thread>

namespace nexora {
// The owner serializes lifecycle and send calls (SessionWorker in the GUI).
// The receiver runs independently. Its callbacks queue work, never re-enter this object.
class LocalChatSession {
public:
    LocalChatSession() = default;
    ~LocalChatSession() { disconnect(); }
    LocalChatSession(const LocalChatSession&) = delete;
    LocalChatSession& operator=(const LocalChatSession&) = delete;
    void setCallbacks(Callbacks callbacks);
    Result hostRoom(std::string username, std::string roomId, CancelToken cancel = {});
    Result joinRoom(std::string username, std::string roomId, CancelToken cancel = {});
    Result sendMessage(std::string text, uint64_t requestId = 0);
    void disconnect();
    bool isConnected() const { return connected_.load(); }
    uint32_t getUserId() const { return registry_.getCurrentUserId(); }
    const std::string& getRoomId() const { return room_; }
private:
    Result start(std::string username, std::string roomId, UserRole role, const CancelToken& cancel);
    Result attach(const std::string& username, UserRole role, const CancelToken& cancel);
    Result drain(uint64_t& revision, bool checkProcesses);
    void receiveLoop();
    void failSession(const Result& result);
    void cleanRemoved(const Recipients& removed);
    void releaseResources();

    Callbacks callbacks_;
    std::string room_;
    Semaphore lock_;
    SharedMemory memory_;
    ProcessManager registry_;
    MessageNotifier notifier_;
    CancelToken stopping_;
    std::atomic_bool connected_{false}, unsafe_{false};
    std::thread receiver_;
};
}
