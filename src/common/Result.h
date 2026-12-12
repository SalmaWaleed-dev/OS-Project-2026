#pragma once
#include <string>
#include <utility>
namespace nexora {
enum class ErrorCode { None, InvalidInput, Timeout, RoomFull, RoomNotFound, DuplicateUsername,
                       QueueFull, PortInUse, ConnectionLost, ProtocolError, RoomClosed,
                       ResourceError, Cancelled };
struct Result {
    ErrorCode code = ErrorCode::None;
    std::string message, detail;
    explicit operator bool() const { return code == ErrorCode::None; }
    static Result success() { return {}; }
    static Result fail(ErrorCode code, std::string message, std::string detail = {}) {
        return {code, std::move(message), std::move(detail)};
    }
};
}
