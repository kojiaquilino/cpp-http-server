#include "http/request.hpp"
#include "http/error.hpp"
#include "http/request_headers.hpp"

#include <algorithm>
#include <utility>

std::optional<std::size_t> find_request_head_end(std::string_view bytes) {
    const auto line_end = bytes.find("\r\n");
    if (line_end == std::string_view::npos) {
        // A trailing CR may be the first half of a delimiter split across reads.
        const auto minimum_line_length = bytes.size() - (bytes.ends_with('\r') ? 1 : 0);
        if (minimum_line_length > max_request_line_bytes) {
            throw http_errors::uri_too_long("HTTP request line exceeds limit.");
        }
    } else if (line_end > max_request_line_bytes) {
        throw http_errors::uri_too_long("HTTP request line exceeds limit.");
    }

    const auto terminator = bytes.find("\r\n\r\n");
    if (terminator != std::string_view::npos) {
        const auto head_end = terminator + 4;
        if (head_end > max_header_bytes) {
            throw http_errors::headers_too_large("HTTP headers exceed byte limit.");
        }
        return head_end;
    }

    if (bytes.size() >= max_header_bytes) {
        throw http_errors::headers_too_large("HTTP headers exceed byte limit.");
    }
    return std::nullopt;
}

RequestHead parse_request_head(std::string_view bytes) {
    const auto head_end = find_request_head_end(bytes);
    if (!head_end || *head_end != bytes.size()) {
        throw http_errors::bad_request("Incomplete or malformed HTTP request head.");
    }

    const auto line_end = bytes.find("\r\n");
    auto request_line = parse_request_line(bytes.substr(0, line_end));
    const auto headers_end = bytes.size() - 4;
    if (headers_end <= line_end) {
        throw http_errors::bad_request("Missing required Host header.");
    }

    std::vector<Header> headers;
    auto remaining = bytes.substr(line_end + 2, headers_end - line_end - 2);
    while (true) {
        const auto separator = remaining.find("\r\n");
        headers.push_back(parse_header_line(remaining.substr(0, separator)));
        if (separator == std::string_view::npos) {
            break;
        }
        remaining.remove_prefix(separator + 2);
    }

    // Preserve validation order: syntax, supported method, then header semantics.
    if (std::find(supported_methods.begin(), supported_methods.end(), request_line.method)
        == supported_methods.end()) {
        throw http_errors::not_implemented("This server supports only GET and POST.");
    }

    const auto framing = validate_request_headers(headers);
    return RequestHead{std::move(request_line), std::move(headers), framing.content_length.value_or(0)};
}

Request complete_request(RequestHead head, std::string body) {
    if (body.size() < head.body_length) {
        throw http_errors::bad_request("Client stopped sending before the request body was complete.");
    }

    body.resize(head.body_length);
    return Request{std::move(head.request_line), std::move(head.headers), std::move(body)};
}
