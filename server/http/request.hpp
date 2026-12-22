#pragma once

#include "http/header.hpp"
#include "http/request_line.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct Request {
    RequestLine request_line;
    std::vector<Header> headers;
    std::optional<std::string> body;
};

struct RequestHead {
    RequestLine request_line;
    std::vector<Header> headers;
    std::size_t body_length;
};

// Includes the request line and the final CRLFCRLF.
inline constexpr std::size_t max_header_bytes{20 * 1024};

/// Returns the number of bytes through the header terminator, or nullopt if incomplete.
/// Throws HTTPError if the request line or header section exceeds its limit.
std::optional<std::size_t> find_request_head_end(std::string_view bytes);

/// Parses and validates a complete request head, including its final CRLFCRLF.
/// Throws HTTPError for malformed requests or unsupported framing.
RequestHead parse_request_head(std::string_view bytes);

/// Constructs an owned request from a validated head and the buffered body.
/// Rejects a short body and ignores bytes beyond Content-Length.
Request complete_request(RequestHead head, std::string body);
