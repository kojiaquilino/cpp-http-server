#pragma once

#include "net/socket.hpp"

#include <chrono>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace net {
    using Clock = std::chrono::steady_clock;
    using Deadline = Clock::time_point;
    inline constexpr auto default_timeout = std::chrono::seconds{10};

    class SocketError : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

    class SocketTimeout : public SocketError {
    public:
        using SocketError::SocketError;
    };

    class DeadlineExceeded : public SocketTimeout {
    public:
        using SocketTimeout::SocketTimeout;
    };

    /// Throws DeadlineExceeded if the operation's total time budget is exhausted.
    void check_deadline(Deadline deadline);

    /// Reads into a nonempty buffer. Returns zero when the peer closes its sending end.
    /// Throws SocketError on transport failure or timeout.
    std::size_t receive_some(const Socket& connection, std::span<char> buffer, Deadline deadline);

    /// Closes the sending half of a TCP connection while allowing further reads.
    void shutdown_send(const Socket& connection);

    /// Sends every byte within the given deadline, retrying interrupted and partial writes.
    void send_all(const Socket& connection, std::string_view bytes, Deadline deadline);
}

// Creates and binds a listener socket to the specified IPv4 address.
Socket create_and_bind_listener_socket_to(std::string bind_ip = "127.0.0.1", int bind_port = 8080);

// Starts listening for incoming connections.
void start_listener(const Socket& listener);

// Accepts and returns the next incoming client connection.
Socket accept_incoming_connection(const Socket& listener);
