#include "http/header.hpp"
#include "http/error.hpp"
#include "http/http_utils.hpp"

#include <algorithm>
#include <utility>

Header parse_header_line(std::string_view line) {
    const auto separator = line.find(':');
    if (separator == std::string_view::npos) {
        throw http_errors::bad_request("Malformed HTTP header: header is malformed without a separator.");
    }

    std::string name{line.substr(0, separator)};
    std::string value{line.substr(separator + 1)};

    if (name.empty()) {
        throw http_errors::bad_request("Malformed HTTP header: header cannot be empty.");
    }
    if (!std::all_of(name.begin(), name.end(), HTTPUtils::is_token_character)) {
        throw http_errors::bad_request("Malformed HTTP header: header name contains an illegal symbol.");
    }

    HTTPUtils::trim(value);
    const auto invalid_value = [](unsigned char c) {
        return (c < 32 && c != '\t') || c == 127;
    };
    if (std::any_of(value.begin(), value.end(), invalid_value)) {
        throw http_errors::bad_request("Malformed HTTP header: header value contains an illegal symbol.");
    }

    return Header{std::move(name), std::move(value)};
}
