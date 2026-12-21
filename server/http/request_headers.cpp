#include "http/request_headers.hpp"
#include "http/error.hpp"
#include "http/host.hpp"
#include "http/http_utils.hpp"

#include <algorithm>
#include <charconv>

namespace {
    void check_duplicate(bool seen, std::string_view header_name) {
        if (seen) {
            throw http_errors::bad_request(
                "Cannot contain duplicate " + std::string{header_name} + " header."
            );
        }
    }

    // Validate and convert Content-Length header value
    std::size_t parse_content_length(std::string_view value) {
        if(std::any_of(
            value.begin(),
            value.end(),
            [](unsigned char c) {
                return (c < '0' || c > '9');
            }
        )) {
            throw http_errors::bad_request("Content-Length must be a valid number");
        }

        std::size_t content_length{};
        auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), content_length);

        // Ensure all characters were consumed in conversion (e.g. ptr at end of string)
        if(ec != std::errc() || ptr != value.data() + value.size()) {
            throw http_errors::bad_request("Content-Length must be a valid number");
        }

        if(content_length > max_body_bytes) {
            throw http_errors::content_too_large("Content-Length exceeds maximum 12MB limit");
        }

        return content_length;
    }
}

RequestFraming validate_request_headers(const std::vector<Header>& headers) {
    bool seen_host = false;
    bool seen_transfer_encoding = false;
    bool seen_allow = false;
    std::optional<std::size_t> content_length;

    for (const auto& [name, value] : headers) {
        const auto normalized = HTTPUtils::lowercase(name);

        if (normalized == "host") {
            check_duplicate(seen_host, "Host");
            validate_host(value);
            seen_host = true;
        } else if (normalized == "content-length") {
            check_duplicate(content_length.has_value(), "Content-Length");
            content_length = parse_content_length(value);
        } else if (normalized == "transfer-encoding") {
            check_duplicate(seen_transfer_encoding, "Transfer-Encoding");
            seen_transfer_encoding = true;
        } else if (normalized == "allow") {
            check_duplicate(seen_allow, "Allow");
            seen_allow = true;
        } else if (normalized == "expect") {
            throw http_errors::expectation_failed("Expect is unsupported.");
        }
    }

    // Reject conflicting framing before checking whether transfer encoding is supported.
    if (seen_transfer_encoding && content_length.has_value()) {
        throw http_errors::bad_request("Transfer-Encoding and Content-Length must not appear together.");
    }
    if (seen_transfer_encoding) {
        throw http_errors::not_implemented("Transfer-Encoding is unsupported.");
    }
    if (!seen_host) {
        throw http_errors::bad_request("HTTP Request header requires at least one \"Host\" header");
    }

    return RequestFraming{content_length};
}
