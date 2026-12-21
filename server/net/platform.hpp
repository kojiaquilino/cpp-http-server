#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#else
#include <cerrno>
#endif

namespace net {
#ifdef _WIN32
    using NativeSocket = SOCKET;
    inline constexpr NativeSocket invalid_socket{INVALID_SOCKET};
#else
    using NativeSocket = int;
    inline constexpr NativeSocket invalid_socket{-1};
#endif

    // Read immediately after a failed socket operation.
    inline int last_socket_error() noexcept {
#ifdef _WIN32
        return WSAGetLastError();
#else
        return errno;
#endif
    }

    inline bool is_interrupted(int error) noexcept {
#ifdef _WIN32
        return error == WSAEINTR;
#else
        return error == EINTR;
#endif
    }

    inline bool is_timed_out(int error) noexcept {
#ifdef _WIN32
        return error == WSAETIMEDOUT;
#else
        return error == EAGAIN || error == EWOULDBLOCK || error == ETIMEDOUT;
#endif
    }
}
