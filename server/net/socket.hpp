#pragma once

#include "net/platform.hpp"

// Owns one native socket handle and releases it on destruction.
class Socket {
public:
    Socket() noexcept = default;
    explicit Socket(net::NativeSocket handle) noexcept;
    ~Socket() noexcept;

    // A socket handle must have exactly one owner.
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;

    net::NativeSocket native_handle() const noexcept;
    bool valid() const noexcept;

private:
    void close() noexcept;
    net::NativeSocket handle_{net::invalid_socket};
};
