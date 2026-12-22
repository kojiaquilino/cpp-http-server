#pragma once

#include "http/error.hpp"

#include <string>
#include <vector>

struct Response {
    int status_code;
    std::string reason_phrase;
    std::string content_type;
    std::string body;
    std::vector<std::string> extra_headers;

    Response(int status_code, std::string reason_phrase, std::string content_type,
             std::string body, std::vector<std::string> extra_headers = {});

    /// Constructs a plain-text error response, including Allow when supplied.
    explicit Response(const HTTPError& error, const std::vector<std::string>& allowed_methods = {});
};

/// Serializes a validated response to HTTP/1.1 bytes.
/// Throws std::invalid_argument if the response contains invalid fields or headers.
std::string serialize_response(const Response& response);
