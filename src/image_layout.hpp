#pragma once

#include "media/image.hpp"

#include <cstddef>

namespace media_detail {
    /// Returns the channel count for a supported pixel format.
    std::size_t channel_count(PixelFormat format);

    /// Checks dimensions, format and multiplication overflow before returning the byte count.
    std::size_t checked_byte_count(std::size_t width, std::size_t height, PixelFormat format);
}
