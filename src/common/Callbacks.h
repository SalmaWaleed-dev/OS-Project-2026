#pragma once
#include "Result.h"
#include "Message.h"
#include "UserInfo.h"
#include <functional>
#include <atomic>
#include <memory>
namespace nexora {
using CancelToken = std::shared_ptr<std::atomic_bool>;
// Installed before start. Never tear down from a callback. Dispatch copies without native locks.
struct Callbacks {
    std::function<void(Message)> onMessage;
    std::function<void(UserList)> onUsers;
    std::function<void(ConnectionStatus)> onStatus;
    std::function<void(Result)> onError;
    std::function<void(UserInfo)> onCurrentUser;
    std::function<void(Result)> onEnded;
    std::function<void(uint64_t, Result)> onSendResult;
};
}
