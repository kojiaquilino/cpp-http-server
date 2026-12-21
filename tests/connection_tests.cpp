#include "app/connection.hpp"
#include "http/error.hpp"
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
#include <string_view>

namespace {
    void require(bool condition, const char* message) {
        if (!condition) {
            throw std::runtime_error{message};
        }
    }

    // Run the actual connection handler using an ephemeral loopback port.
    std::string exchange_request(const Router& router, std::string_view bytes) {
        Socket listener = create_and_bind_listener_socket_to("127.0.0.1", 0);
        start_listener(listener);

        sockaddr_in address{};
#ifdef _WIN32
        int address_size = sizeof(address);
#else
        socklen_t address_size = sizeof(address);
#endif
        require(::getsockname(listener.native_handle(), reinterpret_cast<sockaddr*>(&address), &address_size) == 0,
                "Could not retrieve listener address");

        Socket client{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
        require(client.valid(), "Client socket creation failed");
        require(::connect(client.native_handle(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0,
                "Loopback connection failed");

        auto worker = std::async(std::launch::async, [&] {
            Socket connection = accept_incoming_connection(listener);
            handle_connection(connection, router);
        });

        const auto deadline = net::Clock::now() + net::default_timeout;
        net::send_all(client, bytes, deadline);

        std::string response;
        std::array<char, 4096> buffer{};
        while (true) {
            const auto count = net::receive_some(client, buffer, deadline);
            if (count == 0) {
                break;
            }
            response.append(buffer.data(), count);
        }
        client = Socket{};
        worker.get();
        return response;
    }

    void test_connection_handler() {
        Router router;
        router.register_handler("POST", "/echo", [](const Request& request) {
            return Response{200, "OK", "application/octet-stream", request.body.value_or("")};
        });
        router.register_handler("GET", "/reject", [](const Request&) -> Response {
            throw http_errors::unprocessable_content("Invalid image");
        });
        router.register_handler("GET", "/error", [](const Request&) -> Response {
            throw std::runtime_error{"Unexpected error"};
        });
        router.register_handler("GET", "/invalid-response", [](const Request&) {
            return Response{999, "Invalid", "text/plain", ""};
        });
        router.register_handler("GET", "/", [](const Request&) {
            return Response{200, "OK", "text/plain", "Hello :)"};
        });

        const std::string body{"a\0b\r\n", 5};
        const auto response = exchange_request(router, "POST /echo HTTP/1.1\r\nHost: localhost\r\n"
                                               "Content-Length: 5\r\n\r\n" + body);
        require(response.starts_with("HTTP/1.1 200 OK\r\n"), "Binary request did not reach handler");
        require(response.ends_with("\r\n\r\n" + body), "Binary response changed");

        require(exchange_request(router, "GET /reject HTTP/1.1\r\nHost: localhost\r\n\r\n")
                    .starts_with("HTTP/1.1 422 Unprocessable Content\r\n"),
                "Handler HTTP error was not converted to a response");
        require(exchange_request(router, "GET /error HTTP/1.1\r\nHost: localhost\r\n\r\n")
                    .starts_with("HTTP/1.1 500 Internal Server Error\r\n"),
                "Unexpected handler error did not return 500");
        const auto fallback = exchange_request(router, "GET /invalid-response HTTP/1.1\r\nHost: localhost\r\n\r\n");
        require(fallback.starts_with("HTTP/1.1 500 Internal Server Error\r\n")
                    && fallback.ends_with("\r\n\r\nThe server could not construct a valid response."),
                "Serialization failure did not produce the fallback response");

        require(exchange_request(router, "GET / HTTP/1.1\r\nHost: localhost\r\n\r\n").ends_with("Hello :)"),
                "Connection handler did not recover");
    }
}

int main() {
    try {
        const NetworkRuntime runtime;
        test_connection_handler();
        std::cout << "Connection tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
