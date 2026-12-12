#pragma once
#include "common/Result.h"
#include <cstdint>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace nexora {
// Room IDs have already passed validateRoomId. All suffixes are internal.
inline std::string ipcName(const std::string& room, const std::string& suffix) {
#ifdef _WIN32
    return "Local\\Nexora_" + room + "_" + suffix;
#else
    return "/Nexora_" + std::to_string(getuid()) + "_" + room + "_" + suffix;
#endif
}

#ifdef _WIN32
inline std::wstring wideName(const std::string& name) {
    return {name.begin(), name.end()};
}
#endif

inline Result ipcError(const std::string& operation, unsigned long code) {
    return Result::fail(ErrorCode::ResourceError, "Local chat could not access a system resource.",
                        operation + " failed with OS error " + std::to_string(code));
}
inline Result noLocalRoom() {
    return Result::fail(ErrorCode::RoomNotFound, "Room not found. Check the ID and the host's session.");
}
inline Result localClosed() {
    return Result::fail(ErrorCode::RoomClosed, "The host closed the local room or exited.");
}
inline Result invalidLayout() {
    return Result::fail(ErrorCode::ProtocolError, "This room is damaged or uses a different Nexora version.");
}
}
