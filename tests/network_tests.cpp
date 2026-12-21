#include "net/network.hpp"
#include "net/network_runtime.hpp"

#ifndef _WIN32
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include <array>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {
    void require(bool condition, const char* message) {
        if (!condition) {
            throw std::runtime_error{message};
        }
    }

    void test_socket_ownership() {
        static_assert(!std::is_copy_constructible_v<Socket>);
        static_assert(!std::is_copy_assignable_v<Socket>);
        static_assert(std::is_nothrow_move_constructible_v<Socket>);
        static_assert(std::is_nothrow_move_assignable_v<Socket>);

        Socket owner{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
        require(owner.valid(), "Socket creation failed");
        const auto handle = owner.native_handle();
        Socket moved{std::move(owner)};
        require(!owner.valid() && moved.native_handle() == handle, "Move constructor lost ownership");

        Socket destination{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
        require(destination.valid(), "Second socket creation failed");
        const auto old_handle = destination.native_handle();
        destination = std::move(moved);
        require(!moved.valid() && destination.native_handle() == handle, "Move assignment lost ownership");

        // The previous destination handle must have been closed.
        int type{};
#ifdef _WIN32
        int size = sizeof(type);
        const auto result = ::getsockopt(old_handle, SOL_SOCKET, SO_TYPE, reinterpret_cast<char*>(&type), &size);
#else
        socklen_t size = sizeof(type);
        const auto result = ::getsockopt(old_handle, SOL_SOCKET, SO_TYPE, &type, &size);
#endif
        require(result == -1, "Move assignment leaked the old socket");
    }

    void test_byte_transfers() {
        // Port zero lets the OS choose an unused loopback port.
        Socket listener = create_and_bind_listener_socket_to("127.0.0.1", 0);
        sockaddr_in address{};
#ifdef _WIN32
        int address_size = sizeof(address);
#else
        socklen_t address_size = sizeof(address);
#endif
        require(::getsockname(listener.native_handle(), reinterpret_cast<sockaddr*>(&address), &address_size) == 0,
                "Could not retrieve listener address");
        start_listener(listener);

        Socket client{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
        require(client.valid(), "Client socket creation failed");
        require(::connect(client.native_handle(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0,
                "Loopback connection failed");
        Socket server = accept_incoming_connection(listener);

        const std::string payload{"a\0bcdef", 7};
        const auto deadline = net::Clock::now() + net::default_timeout;
        net::send_all(client, payload, deadline);

        std::array<char, 3> buffer{};
        std::string received;
        while (received.size() < payload.size()) {
            const auto count = net::receive_some(server, buffer, deadline);
            require(count > 0 && count <= buffer.size(), "Unexpected receive count");
            received.append(buffer.data(), count);
        }
        require(received == payload, "Byte transfer corrupted binary data");

        // A receiver runs concurrently so the test does not depend on TCP buffer capacity.
        const std::string large_payload(150000, 'x');
        auto reader = std::async(std::launch::async, [&] {
            std::array<char, 4096> chunk{};
            std::string result;
            while (result.size() < large_payload.size()) {
                const auto count = net::receive_some(server, chunk, deadline);
                require(count > 0, "Peer closed during multi-chunk transfer");
                result.append(chunk.data(), count);
            }
            return result;
        });
        net::send_all(client, large_payload, deadline);
        require(reader.get() == large_payload, "Multi-chunk send lost bytes");

        const auto expired = net::Clock::now();
        try {
            net::receive_some(server, buffer, expired);
            throw std::runtime_error{"Expired deadline was accepted"};
        } catch (const net::DeadlineExceeded&) {
        }

        client = Socket{};
        require(net::receive_some(server, buffer, deadline) == 0, "Peer closure must return zero");
    }
}

int main() {
    try {
        const NetworkRuntime runtime;
        test_socket_ownership();
        test_byte_transfers();
        std::cout << "Networking tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
