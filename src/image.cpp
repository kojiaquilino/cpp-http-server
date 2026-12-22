#include "media/image.hpp"
#include "image_layout.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace media_detail {
    std::size_t channel_count(PixelFormat format) {
        switch (format) {
            case PixelFormat::Gray8:
                return 1;
            case PixelFormat::RGB8:
                return 3;
        }
        throw std::invalid_argument("Unsupported pixel format");
    }

    std::size_t checked_byte_count(std::size_t width, std::size_t height, PixelFormat format) {
        if (width == 0 || height == 0) {
            throw std::invalid_argument("Dimensions must be greater than zero");
        }

        const auto channels = channel_count(format);
        const auto maximum = std::numeric_limits<std::size_t>::max();

        // Check each multiplication before performing it to avoid unsigned wraparound.
        if (width > maximum / height) {
            throw std::overflow_error("Pixel count overflow");
        }
        const auto pixel_count = width * height;

        if (pixel_count > maximum / channels) {
            throw std::overflow_error("Byte count overflow");
        }
        return pixel_count * channels;
    }
}

Image::Image(std::size_t width, std::size_t height, PixelFormat format,
             const std::vector<std::uint8_t>& pixels)
    : Image{width, height, format, std::vector<std::uint8_t>{pixels}} {}

Image::Image(std::size_t width, std::size_t height, PixelFormat format,
             std::vector<std::uint8_t>&& pixels)
    : width{width}, height{height}, format{format}, pixels{std::move(pixels)} {
    validate();
}

void Image::validate() const {
    const auto required_size = media_detail::checked_byte_count(width, height, format);
    if (pixels.size() != required_size) {
        throw std::invalid_argument("Pixel storage size does not match dimensions");
    }
}
