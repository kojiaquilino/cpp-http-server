#pragma once

#include "http/header.hpp"

#include <cstddef>
#include <optional>
#include <vector>

inline constexpr std::size_t max_body_bytes{12 * 1024 * 1024};

struct RequestFraming {
    std::optional<std::size_t> content_length;
};

/// Validates request-specific headers and determines the body length.
/// Throws HTTPError for invalid or unsupported framing.
RequestFraming validate_request_headers(const std::vector<Header>& headers);
