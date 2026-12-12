#include "WinsockRuntime.h"
#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#endif
#include <algorithm>

namespace nexora {
WinsockRuntime::WinsockRuntime() {
#ifdef _WIN32
    WSADATA data{};
    const int error = WSAStartup(MAKEWORD(2,2), &data);
    if (error != 0)
        result_ = Result::fail(ErrorCode::ResourceError, "Could not start Windows networking.",
                               "WSAStartup " + std::to_string(error));
#endif
}
WinsockRuntime::~WinsockRuntime() {
#ifdef _WIN32
    if (result_) WSACleanup();
#endif
}

namespace net {
int lastError() {
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}
bool retryable(int e) {
#ifdef _WIN32
    return e == WSAEINTR || e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return e == EINTR || e == EAGAIN || e == EWOULDBLOCK || e == EINPROGRESS;
#endif
}
Result failure(const char* operation, int error) {
    return Result::fail(ErrorCode::ConnectionLost, "Network connection failed. Check the address, port and host.",
                        std::string(operation) + " failed, socket error " + std::to_string(error));
}

void UniqueSocket::reset(Socket handle) {
    if (handle_ != Invalid) {
#ifdef _WIN32
        closesocket(handle_);
#else
        ::close(handle_);
#endif
    }
    handle_ = handle;
}

void interrupt(Socket s) {
    if (s == Invalid) return;
#ifdef _WIN32
    ::shutdown(s, SD_BOTH);
#else
    ::shutdown(s, SHUT_RDWR);
#endif
}

Result prepare(Socket s) {
#ifdef _WIN32
    u_long nonblocking = 1;
    if (ioctlsocket(s, FIONBIO, &nonblocking) == Failed) return failure("ioctlsocket", lastError());
#else
    const int flags = fcntl(s, F_GETFL);
    if (flags < 0 || fcntl(s, F_SETFL, flags | O_NONBLOCK) < 0)
        return failure("fcntl", lastError());
#endif
    return {};
}

// Windows signals failed connects in exceptfds. On Linux poll also supports high fd numbers.
Result wait(Socket s, bool writing, Deadline deadline, const CancelToken& cancel) {
    for (;;) {
        if (cancel && cancel->load()) return Result::fail(ErrorCode::Cancelled, "Connection cancelled.");
        const auto now = Clock::now();
        if (now >= deadline) return Result::fail(ErrorCode::Timeout, "Network operation timed out.");
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
        const int ms = static_cast<int>(std::clamp<int64_t>(remaining.count(), 1, cancel ? 50 : 5000));
#ifdef _WIN32
        fd_set ready, errors;
        FD_ZERO(&ready);
        FD_ZERO(&errors);
        FD_SET(s, &ready);
        FD_SET(s, &errors);
        timeval tv{ms / 1000, (ms % 1000) * 1000};
        const int count = ::select(0, writing ? nullptr : &ready, writing ? &ready : nullptr, &errors, &tv);
#else
        pollfd fd{s, static_cast<short>(writing ? POLLOUT : POLLIN), 0};
        const int count = ::poll(&fd, 1, ms);
#endif
        if (count > 0) return {};
        if (count == Failed) {
            const int e = lastError();
            if (!retryable(e)) return failure("socket wait", e);
        }
    }
}

Result connectIPv4(Socket s, const std::string& ip, int port, Deadline deadline, const CancelToken& cancel) {
    if (auto r = validatePort(port); !r) return r;
    if (auto r = validateIPv4(ip); !r) return r;
    if (cancel && cancel->load()) return Result::fail(ErrorCode::Cancelled, "Connection cancelled.");
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, ip.c_str(), &target.sin_addr) != 1)
        return Result::fail(ErrorCode::InvalidInput, "Enter an IPv4 address.");
    if (::connect(s, reinterpret_cast<sockaddr*>(&target), sizeof(target)) != Failed) return {};
    const int e = lastError();
    if (!retryable(e)) return failure("connect", e);
    if (auto r = wait(s, true, deadline, cancel); !r) return r;
    int error = 0;
    SocketLength len = sizeof(error);
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &len) == Failed)
        return failure("SO_ERROR", lastError());
    return error ? failure("connect", error) : Result{};
}
} // namespace net
} // namespace nexora
