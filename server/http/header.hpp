#pragma once

#include <string>
#include <string_view>

struct Header {
    std::string name;
    std::string value;
};

/// Parses a header line and trims optional whitespace around its value.
/// Throws HTTPError for malformed names or values.
Header parse_header_line(std::string_view line);
