#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif
#include "common/Callbacks.h"
#include "common/Constants.h"
#include <chrono>

namespace nexora {
// Declare first in socket owners so its destructor runs last.
class WinsockRuntime {
public:
    WinsockRuntime();
    ~WinsockRuntime();
    WinsockRuntime(const WinsockRuntime&) = delete;
    WinsockRuntime& operator=(const WinsockRuntime&) = delete;
    const Result& status() const { return result_; }
private:
    Result result_;
};

namespace net {
#ifdef _WIN32
using Socket = SOCKET;
using SocketLength = int;
inline constexpr Socket Invalid = INVALID_SOCKET;
inline constexpr int Failed = SOCKET_ERROR;
#else
using Socket = int;
using SocketLength = socklen_t;
inline constexpr Socket Invalid = -1;
inline constexpr int Failed = -1;
#endif
using Clock = std::chrono::steady_clock;
using Deadline = Clock::time_point;
inline Deadline after(int ms = TimeoutMs) { return Clock::now() + std::chrono::milliseconds(ms); }
int lastError();
bool retryable(int error);
Result failure(const char* operation, int error);
Result prepare(Socket socket);
Result wait(Socket socket, bool writing, Deadline deadline, const CancelToken& cancel = {});
Result connectIPv4(Socket socket, const std::string& ip, int port, Deadline deadline,
                   const CancelToken& cancel = {});
void interrupt(Socket socket);

class UniqueSocket {
public:
    explicit UniqueSocket(Socket handle = Invalid) : handle_(handle) {}
    ~UniqueSocket() { reset(); }
    UniqueSocket(const UniqueSocket&) = delete;
    UniqueSocket(UniqueSocket&& other) noexcept : handle_(other.release()) {}
    UniqueSocket& operator=(const UniqueSocket&) = delete;
    Socket get() const { return handle_; }
    Socket release() { Socket s = handle_; handle_ = Invalid; return s; }
    void reset(Socket handle = Invalid);
private:
    Socket handle_;
};
} // namespace net
} // namespace nexora
