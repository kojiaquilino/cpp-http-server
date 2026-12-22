#include "app/connection.hpp"
#include "http/error.hpp"
#include "http/request.hpp"
#include "http/response.hpp"
#include "net/network.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace {
    constexpr std::size_t receive_buffer_size = 4096;
    using ReceiveBuffer = std::array<char, receive_buffer_size>;

    Request receive_body(const Socket& connection, RequestHead head,
                         std::string body, ReceiveBuffer& buffer, net::Deadline deadline) {
        try {
            net::check_deadline(deadline);
            while (body.size() < head.body_length) {
                const auto remaining = head.body_length - body.size();
                const auto count = net::receive_some(
                    connection, std::span{buffer}.first(std::min(remaining, buffer.size())), deadline
                );
                if (count == 0) {
                    throw http_errors::bad_request("Client stopped sending before the request body was complete.");
                }
                body.append(buffer.data(), count);
            }

            net::check_deadline(deadline);
            return complete_request(std::move(head), std::move(body));
        } catch (const net::DeadlineExceeded&) {
            throw http_errors::request_timeout("Request rejected: receive deadline expired");
        } catch (const net::SocketTimeout&) {
            throw http_errors::request_timeout("Timed out while receiving the request.");
        }
    }

    std::optional<Request> receive_request(const Socket& connection) {
        ReceiveBuffer buffer{};
        std::string incoming;

        // Reading the headers and body consumes one shared receive budget.
        const auto deadline = net::Clock::now() + net::default_timeout;
        try {
            while (true) {
                const auto count = net::receive_some(connection, buffer, deadline);
                if (count == 0) {
                    if (incoming.empty()) {
                        return std::nullopt;
                    }
                    throw http_errors::bad_request("Client stopped sending before HTTP headers were complete.");
                }
                incoming.append(buffer.data(), count);

                const auto head_end = find_request_head_end(incoming);
                if (head_end) {
                    auto head = parse_request_head(std::string_view{incoming}.substr(0, *head_end));
                    // A TCP read may contain both the final header bytes and part of the body.
                    auto body = incoming.substr(*head_end, head.body_length);
                    return receive_body(connection, std::move(head), std::move(body), buffer, deadline);
                }
            }
        } catch (const net::DeadlineExceeded&) {
            throw http_errors::request_timeout("Request rejected: receive deadline expired.");
        } catch (const net::SocketTimeout&) {
            throw http_errors::request_timeout("Timed out while receiving HTTP headers.");
        }
    }

    std::optional<Response> response_for_connection(const Socket& connection, const Router& router) {
        try {
            const auto request = receive_request(connection);
            if (!request) {
                return std::nullopt;
            }
            return router.dispatch(*request);
        } catch (const HTTPError& error) {
            std::cerr << "HTTP request rejected: " << error.what() << '\n';
            return Response{error};
        } catch (const net::SocketError& error) {
            std::cerr << "Connection failed: " << error.what() << '\n';
            return std::nullopt;
        } catch (const std::exception& error) {
            std::cerr << "Request processing failed: " << error.what() << '\n';
            return Response{http_errors::internal_server_error("An unknown error occurred while processing the request.")};
        }
    }

    std::string serialize_or_error(const Response& response) {
        try {
            return serialize_response(response);
        } catch (const std::exception& error) {
            std::cerr << "Response serialization failed: " << error.what() << '\n';
            return serialize_response(Response{http_errors::internal_server_error(
                "The server could not construct a valid response."
            )});
        }
    }

    void finish_connection(const Socket& connection) {
        // Send FIN before draining queued input. Closing with unread bytes can
        // reset a TCP connection and cause the client to lose the response.
        // Limit both time and bytes so a client cannot keep this server busy indefinitely.
        constexpr auto drain_timeout = std::chrono::milliseconds{250};
        constexpr std::size_t max_drain_bytes = 64 * 1024;

        try {
            net::shutdown_send(connection);
            const auto deadline = net::Clock::now() + drain_timeout;
            ReceiveBuffer buffer{};
            std::size_t remaining = max_drain_bytes;

            while (remaining > 0) {
                const auto count = net::receive_some(
                    connection, std::span{buffer}.first(std::min(remaining, buffer.size())), deadline
                );
                if (count == 0) {
                    return;
                }
                remaining -= count;
            }
        } catch (const net::SocketError&) {
            // The response was already sent. A timeout or disconnect ends the drain.
        }
    }
}

void handle_connection(const Socket& connection, const Router& router) {
    try {
        const auto response = response_for_connection(connection, router);
        if (!response) {
            return;
        }

        const auto bytes = serialize_or_error(*response);
        net::send_all(connection, bytes, net::Clock::now() + net::default_timeout);
        finish_connection(connection);
    } catch (const std::exception& error) {
        std::cerr << "Connection handling failed: " << error.what() << '\n';
    }
}
