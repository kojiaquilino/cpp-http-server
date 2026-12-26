#pragma once

#include "media/image.hpp"

#include <cstdint>
#include <variant>
#include <vector>

namespace image {
    struct GrayscaleOperation {};
    struct ThresholdOperation { std::uint8_t cutoff; };
    struct BoxBlurOperation {};
    struct GaussianBlurOperation { int radius; double sigma; };
    struct SobelOperation {};

    using Operation = std::variant<
        GrayscaleOperation,
        ThresholdOperation,
        BoxBlurOperation,
        GaussianBlurOperation,
        SobelOperation
    >;
}

/// Applies operations in order to an independent copy, leaving the input unchanged.
Image apply_pipeline(const Image& image, const std::vector<image::Operation>& operations);
