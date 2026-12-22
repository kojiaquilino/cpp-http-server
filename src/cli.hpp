#pragma once

#include "media/pipeline.hpp"

#include <span>
#include <string_view>
#include <vector>

namespace cli {
    std::string_view usage() noexcept;

    /// Parses operation arguments into an ordered pipeline.
    /// Throws for unsupported flags or missing or malformed parameters.
    std::vector<PipelineOperation> parse_operations(std::span<const std::string_view> arguments);
}
