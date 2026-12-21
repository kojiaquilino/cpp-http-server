#pragma once

#include "http/request.hpp"
#include "net/socket.hpp"

#include <chrono>
#include <string_view>

// Sends a response payload through the specified socket connection.
void send_response(const Socket& connection, std::string_view bytes);

// Receives and parses an HTTP request from the specified socket connection.
RequestData receive_request(const Socket& connection) noexcept;