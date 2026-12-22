#pragma once

#include "media/image.hpp"

#include <algorithm>
#include <cstddef>

namespace media_detail {
    // Coordinates are valid in the image before applying the signed offset.
    // Clamp the offset before adding or subtracting to avoid unsigned wraparound.
    inline std::size_t clamp_coordinate(std::size_t coordinate, int offset, std::size_t extent) {
        if (offset < 0) {
            const auto distance = static_cast<std::size_t>(-static_cast<long long>(offset));
            return coordinate - std::min(coordinate, distance);
        }
        const auto distance = static_cast<std::size_t>(offset);
        return coordinate + std::min(extent - 1 - coordinate, distance);
    }

    // Gray8 pixels and the Gaussian intermediate buffer share this row-major layout.
    inline std::size_t sample_index(const Image& image, std::size_t x, std::size_t y,
                                    int dx, int dy) {
        const auto sample_x = clamp_coordinate(x, dx, image.width);
        const auto sample_y = clamp_coordinate(y, dy, image.height);
        return sample_y * image.width + sample_x;
    }
}
