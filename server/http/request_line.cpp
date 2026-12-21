#include "http/request_line.hpp"
#include "http/error.hpp"
#include "http/http_utils.hpp"

#include <algorithm>
#include <string_view>

bool request_line::has_invalid_method_character(std::string_view method) {
    return !std::all_of(method.begin(), method.end(), HTTPUtils::is_token_character);
}

bool request_line::has_invalid_target_character(std::string_view target) {
    return std::any_of(target.begin(), target.end(), [](unsigned char c) {
        return c <= 32 || c >= 127 || c == '#';
    });
}

RequestLine parse_request_line(std::string_view line) {
    if (line.size() > max_request_line_bytes) {
        throw http_errors::uri_too_long("HTTP request line exceeds limit.");
    }

    // The request line has exactly three fields separated by single spaces.
    const auto method_end = line.find(' ');
    if (method_end == std::string_view::npos) {
        throw http_errors::bad_request("Malformed request line in incoming HTTP request.");
    }

    const auto target_end = line.find(' ', method_end + 1);
    if (target_end == std::string_view::npos || line.find(' ', target_end + 1) != std::string_view::npos) {
        throw http_errors::bad_request("Malformed request line in incoming HTTP request.");
    }

    const auto method = line.substr(0, method_end);
    const auto target = line.substr(method_end + 1, target_end - method_end - 1);
    const auto version = line.substr(target_end + 1);

    if (method.empty()) {
        throw http_errors::bad_request("Request fields in HTTP request must be nonempty.");
    }
    if (request_line::has_invalid_method_character(method)) {
        throw http_errors::bad_request("Request line contains an invalid HTTP method.");
    }
    if (target.empty()) {
        throw http_errors::bad_request("Request fields in HTTP request must be nonempty.");
    }
    if (target.front() != '/') {
        throw http_errors::bad_request("Requested path must start with '/'.");
    }
    if (request_line::has_invalid_target_character(target)) {
        throw http_errors::bad_request("Request line contains an invalid HTTP target.");
    }
    if (version.empty()) {
        throw http_errors::bad_request("Request fields in HTTP request must be nonempty.");
    }
    if (version != "HTTP/1.1") {
        throw http_errors::bad_request("HTTP requests require version HTTP/1.1.");
    }

    return RequestLine{std::string{method}, std::string{target}, std::string{version}};
}
