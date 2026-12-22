#include "http/response.hpp"
#include "http/header.hpp"
#include "http/http_utils.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

Response::Response(int status_code, std::string reason_phrase, std::string content_type,
                   std::string body, std::vector<std::string> extra_headers)
    : status_code{status_code}, reason_phrase{std::move(reason_phrase)},
      content_type{std::move(content_type)}, body{std::move(body)},
      extra_headers{std::move(extra_headers)} {}

Response::Response(const HTTPError& error, const std::vector<std::string>& allowed_methods)
    : Response{error.status_code, error.reason_phrase, "text/plain", error.what()} {
    if (allowed_methods.empty()) {
        return;
    }

    std::string methods;
    for (const auto& method : allowed_methods) {
        if (!methods.empty()) {
            methods += ", ";
        }
        methods += method;
    }
    extra_headers.push_back("Allow: " + methods);
}

namespace {
    constexpr std::array<std::string_view, 3> reserved_headers{
        "content-length", "content-type", "connection"
    };

    bool valid_response_field(std::string_view value) {
        // Control characters could inject a new status line or header.
        return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return c >= 32 && c != 127;
        });
    }
}

std::string serialize_response(const Response& response) {
    const auto& [status_code, reason_phrase, content_type, body, extra_headers] = response;

    if (status_code < 100 || status_code > 599) {
        throw std::invalid_argument("Invalid status code: outside range 100-599");
    }
    if (!valid_response_field(reason_phrase)) {
        throw std::invalid_argument("Invalid reason phrase: contains invalid characters or is empty");
    }
    if (!valid_response_field(content_type)) {
        throw std::invalid_argument("Invalid content type: contains invalid characters or is empty");
    }

    std::string serialized = std::format(
        "HTTP/1.1 {} {}\r\n"
        "Content-Type: {}\r\n"
        "Content-Length: {}\r\n"
        "Connection: close\r\n", status_code, reason_phrase, content_type, body.size()
    );

    for (const auto& line : extra_headers) {
        try {
            const auto header = parse_header_line(line);
            const auto normalized = HTTPUtils::lowercase(header.name);

            // Only the serializer may generate these response framing headers.
            if (std::find(reserved_headers.begin(), reserved_headers.end(), normalized)
                != reserved_headers.end()) {
                throw std::invalid_argument("Invalid response header.");
            }
            serialized += header.name + ": " + header.value + "\r\n";
        } catch (const HTTPError&) {
            throw std::invalid_argument("Invalid response header.");
        }
    }

    serialized.append("\r\n");
    serialized.append(body);
    return serialized;
}
