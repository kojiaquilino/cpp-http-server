#include "net/network.hpp"

#ifdef _WIN32
#include <ws2tcpip.h> // Windows TCP/IP address and name-resolution helpers
#else
#include <arpa/inet.h>  // IP address conversion functions
#include <netinet/in.h> // Internet address structures and constants
#include <sys/socket.h> // POSIX socket API
#include <sys/time.h>   // timeval and time-related socket types
#endif


#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
    void check_socket_error(int result, std::string_view operation) {
        if (result == -1) {
            const int error = net::last_socket_error();
            throw net::SocketError{
                std::string{operation} + "() failed with error code: " + std::to_string(error)
            };
        }
    }

    // Winsock accepts milliseconds, while POSIX expects a timeval.
    void set_socket_timeout(
        const Socket& connection,
        int option,
        std::chrono::milliseconds remaining
    ) {
#ifdef _WIN32
        const DWORD timeout{
            static_cast<DWORD>(remaining.count())
        };

        const int result{
            ::setsockopt(
                connection.native_handle(),
                SOL_SOCKET,
                option,
                reinterpret_cast<const char*>(&timeout),
                static_cast<int>(sizeof(timeout))
            )
        };
#else
        timeval timeout{};
        timeout.tv_sec =
            static_cast<decltype(timeout.tv_sec)>(
                remaining.count() / 1000
            );
        timeout.tv_usec =
            static_cast<decltype(timeout.tv_usec)>(
                (remaining.count() % 1000) * 1000
            );

        const int result{
            ::setsockopt(
                connection.native_handle(),
                SOL_SOCKET,
                option,
                &timeout,
                static_cast<socklen_t>(sizeof(timeout))
            )
        };
#endif
        check_socket_error(result, "setsockopt");
    }

    Socket configure_new_connection(net::NativeSocket accepted_handle) {
        Socket connection{accepted_handle};

#ifdef __APPLE__
        // Prevent SIGPIPE from terminating the server when a client disconnects.
        const int enabled{1};

        check_socket_error(
            ::setsockopt(
                connection.native_handle(),
                SOL_SOCKET,
                SO_NOSIGPIPE,
                &enabled,
                static_cast<socklen_t>(sizeof(enabled))
            ),
            "setsockopt(SO_NOSIGPIPE)"
        );
#endif

        return connection;
    }
}


Socket create_and_bind_listener_socket_to(std::string bind_ip, int bind_port) {
    // Create raw listener socket and store handle
    net::NativeSocket raw_listener_handle{
        ::socket(
            AF_INET,
            SOCK_STREAM,
            IPPROTO_TCP
        )
    };

    if(raw_listener_handle == net::invalid_socket) {
        throw net::SocketError("socket() failed with error code: " + std::to_string(net::last_socket_error()));
    }

    // Create listener socket wrapper
    Socket listener{raw_listener_handle};

#ifndef _WIN32
    // Allow restarting the listener while previous connections are in TIME_WAIT.
    const int reuse_address{1};
    check_socket_error(
        ::setsockopt(listener.native_handle(), SOL_SOCKET, SO_REUSEADDR,
                     &reuse_address, sizeof(reuse_address)),
        "setsockopt(SO_REUSEADDR)"
    );
#endif

    sockaddr_in address{};               // IPv4 socket address structure zero-initialized
    address.sin_family = AF_INET;        // Specify IPv4 address
    address.sin_port = htons(bind_port); // Set port and convert host integer byte order to network byte order (match endianness)
    
// Converts address to binary representation (conversion is platform-specific)
// Used for validating address to bind socket to
#ifdef _WIN32
    const int converted_bind_address{
        ::InetPtonA(
            AF_INET,            // Address family: IPv4
            bind_ip.c_str(),    // IP address to bind listener socket to (to listen on)
            &address.sin_addr   // Output buffer for binary address
        )
    };
#else
    const int converted_bind_address{
        ::inet_pton(
            AF_INET,            // Address family: IPv4
            bind_ip.c_str(),    // IP address to bind listener socket to (to listen on)
            &address.sin_addr   // Output buffer for binary address
        )
    };
#endif
    if(converted_bind_address != 1) {
        throw std::invalid_argument{"Invalid IPv4 bind address."};
    }

    // Bind socket to local ip address and port
    check_socket_error(
        ::bind(
            listener.native_handle(),
            reinterpret_cast<const sockaddr*>(&address),
            static_cast<int>(sizeof(address))
        ),
        "bind"
    );

    // Return listener wrapper containing handle to listener socket
    return listener;
}

void start_listener(const Socket& listener) {
    // Start listening on address and port via listener socket
    check_socket_error(
        ::listen(
            listener.native_handle(), // listening socket handle
            SOMAXCONN                        // maximum pending connection queue size
        ),
        "listen"                             // label for check_socket_error
    );

}

Socket accept_incoming_connection(const Socket& listener) {
    while(true) {
        // Block until accepting a new incoming connection.
        const net::NativeSocket accepted_handle{
            ::accept(listener.native_handle(), nullptr, nullptr)
        };

        if(accepted_handle != net::invalid_socket) {
            return configure_new_connection(accepted_handle);
        }

        const int error = net::last_socket_error();
        if (net::is_interrupted(error)) {
            continue;
        }

        throw net::SocketError{
            "accept() failed with error code: " + std::to_string(error)
        };
    }
}

namespace {
    constexpr std::size_t max_chunk_bytes = 65536;

    void configure_timeout(const Socket& connection, int option, net::Deadline deadline) {
        const auto now = net::Clock::now();
        if (now >= deadline) {
            throw net::DeadlineExceeded{"Socket deadline expired"};
        }

        // Round up so a positive remaining duration never becomes a zero
        // socket timeout, which would disable the timeout.
        const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(deadline - now);
        const auto maximum = std::chrono::milliseconds{std::numeric_limits<int>::max()};
        set_socket_timeout(connection, option, std::min(remaining, maximum));
    }

    [[noreturn]] void throw_transfer_error(int error, std::string_view operation) {
        const std::string message = std::string{operation} + "() failed with error code: "
                                    + std::to_string(error);
        if (net::is_timed_out(error)) {
            throw net::SocketTimeout{message};
        }
        throw net::SocketError{message};
    }
}

namespace net {
    void check_deadline(Deadline deadline) {
        if (Clock::now() >= deadline) {
            throw DeadlineExceeded{"Socket deadline expired"};
        }
    }

    std::size_t receive_some(const Socket& connection, std::span<char> buffer, Deadline deadline) {
        if (buffer.empty()) {
            throw std::invalid_argument{"Receive buffer must not be empty"};
        }

        const auto chunk_size = static_cast<int>(std::min(buffer.size(), max_chunk_bytes));
        while (true) {
            configure_timeout(connection, SO_RCVTIMEO, deadline);
            const auto received = ::recv(connection.native_handle(), buffer.data(), chunk_size, 0);

            if (received > 0) {
                check_deadline(deadline);
                return static_cast<std::size_t>(received);
            }
            if (received == 0) {
                return 0;
            }

            const int error = last_socket_error();
            if (is_interrupted(error)) {
                continue; // Recalculate the remaining time from the same deadline.
            }
            throw_transfer_error(error, "recv");
        }
    }

    void shutdown_send(const Socket& connection) {
#ifdef _WIN32
        constexpr int direction = SD_SEND;
#else
        constexpr int direction = SHUT_WR;
#endif
        check_socket_error(::shutdown(connection.native_handle(), direction), "shutdown");
    }

    void send_all(const Socket& connection, std::string_view bytes, Deadline deadline) {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        while (!bytes.empty()) {
            configure_timeout(connection, SO_SNDTIMEO, deadline);
            const auto chunk_size = static_cast<int>(std::min(bytes.size(), max_chunk_bytes));
            const auto sent = ::send(connection.native_handle(), bytes.data(), chunk_size, flags);

            if (sent > 0) {
                bytes.remove_prefix(static_cast<std::size_t>(sent));
                continue;
            }
            if (sent == 0) {
                throw SocketError{"Socket send made no progress"};
            }

            const int error = last_socket_error();
            if (is_interrupted(error)) {
                continue;
            }
            throw_transfer_error(error, "send");
        }

        check_deadline(deadline);
    }
}
