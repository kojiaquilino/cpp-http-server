#include "net/socket_io.hpp"
#include "net/network.hpp"

#include <iostream>
#include <string>

void send_response(const Socket& connection, std::string_view bytes) {
    net::send_all(connection, bytes, net::Clock::now() + net::default_timeout);
}

/// @brief Receives and parses one HTTP request from the client connection.
/// @param connection The client socket from which request bytes are received.
/// @return The parsed request or a request error.
RequestData receive_request(const Socket& connection) noexcept {
    char buffer[receive_buffer_size]{};
    std::string incoming_bytes;
    // Headers and body share a single receive budget.
    const auto deadline = net::Clock::now() + net::default_timeout;
    
    try {
        // Continuously accumulate bytes from incoming HTTP request
        while(true) {

            const auto received_bytes = net::receive_some(connection, buffer, deadline);

            if (received_bytes > 0) {
                incoming_bytes.append(buffer, received_bytes);

                // Check early if request line is too long, in order to potentially return
                // status code 414: URI Too Long early rather than waiting for 431
                const auto request_line_end = incoming_bytes.find("\r\n");

                if(request_line_end != std::string::npos) {
                    if(request_line_end > max_request_line_bytes) {
                        throw http_errors::uri_too_long(
                            "HTTP request line exceeds limit."
                        );
                    }
                } else {
                    // A trailing '\r' might begin a delimiter completed by the next read: 
                    // do not count against budget
                    const auto minimum_line_length =
                        incoming_bytes.size()
                        - (!incoming_bytes.empty() && incoming_bytes.back() == '\r' ? 1 : 0);

                    if(minimum_line_length > max_request_line_bytes) {
                        throw http_errors::uri_too_long(
                            "HTTP request line exceeds limit."
                        );
                    }
                }

                // Check for end of header section
                const auto headers_end_idx = incoming_bytes.find("\r\n\r\n");

                if(headers_end_idx != std::string::npos) {
                    // Compare up to header terminator start + 4 characters
                    if(headers_end_idx + 4 > max_header_bytes) {
                        std::cerr << "Rejected connection: HTTP headers exceed byte limit.\n";
                        throw http_errors::headers_too_large("HTTP headers exceed byte limit.");
                    }

                    return process_request(connection, buffer, incoming_bytes, headers_end_idx, deadline);

                } else if(incoming_bytes.size() >= max_header_bytes) {
                    std::cerr << "Rejected connection: HTTP headers exceed byte limit.\n";
                    throw http_errors::headers_too_large("HTTP headers exceed byte limit.");
                }
            } 
            
            // Connection closed by client
            else if(received_bytes == 0) {
                if(!incoming_bytes.empty()) {
                    throw http_errors::bad_request(
                        "Client stopped sending before HTTP headers were complete."
                    );
                }

                break; // No request bytes received; close without responding.
            }

        }
    } catch (const net::DeadlineExceeded&) {
        return RequestError{http_errors::request_timeout("Request rejected: receive deadline expired.")};
    } catch (const net::SocketTimeout&) {
        return RequestError{http_errors::request_timeout("Timed out while receiving HTTP headers.")};
    } catch(const HTTPError& http_error) {
        std::cerr << "Rejected connection: " << http_error.what() << '\n';
        return RequestError{http_error};

    } catch(const std::exception& error) {
        std::cerr << "Rejected HTTP request: " << error.what() << '\n';
    }

    // Default return for all errors/invalid requests
    return RequestError{http_errors::unknown_error("An unknown error occurred.")};
}
