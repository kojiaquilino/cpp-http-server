#include "net/socket.hpp"

#ifndef _WIN32
#include <unistd.h>
#endif

#include <utility>

Socket::Socket(net::NativeSocket handle) noexcept
    : handle_{handle} {}

Socket::~Socket() noexcept {
    close();
}

void Socket::close() noexcept {
    if (!valid()) {
        return;
    }

    // Closing in a destructor must never throw or retry a released handle.
    const auto handle = std::exchange(handle_, net::invalid_socket);
#ifdef _WIN32
    ::closesocket(handle);
#else
    ::close(handle);
#endif
}

net::NativeSocket Socket::native_handle() const noexcept {
    return handle_;
}

bool Socket::valid() const noexcept {
    return handle_ != net::invalid_socket;
}

Socket::Socket(Socket&& other) noexcept
    : handle_{std::exchange(other.handle_, net::invalid_socket)} {}

Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, net::invalid_socket);
    }
    return *this;
}
