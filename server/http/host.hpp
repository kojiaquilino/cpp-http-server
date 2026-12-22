#pragma once

#include <string_view>

/// Validates the authority in a Host header, including an optional numeric port.
void validate_host(std::string_view authority);
