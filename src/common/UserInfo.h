#pragma once
#include "ChatTypes.h"
#include <cstdint>
#include <string>
#include <vector>
namespace nexora {
struct UserInfo {
    uint32_t userId{};
    std::string username;
    UserRole role = UserRole::Join;
    bool isOnline = true;
};
using UserList = std::vector<UserInfo>;
}
