#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

enum class PixelFormat {
    Gray8, // One 8-bit channel per pixel.
    RGB8   // Three 8-bit channels per pixel.
};

/// Owns tightly packed, row-major pixels in Gray8 or RGB8 format.
struct Image {
    std::size_t width;
    std::size_t height;
    PixelFormat format;
    std::vector<std::uint8_t> pixels;

    /// Constructs an image by copying the supplied pixel storage.
    Image(std::size_t width, std::size_t height, PixelFormat format,
          const std::vector<std::uint8_t>& pixels);

    /// Constructs an image by taking ownership of the supplied pixel storage.
    Image(std::size_t width, std::size_t height, PixelFormat format,
          std::vector<std::uint8_t>&& pixels);

    /// Throws std::invalid_argument for invalid dimensions, format, or storage size.
    /// Throws std::overflow_error if the required byte count cannot be represented.
    void validate() const;
};
