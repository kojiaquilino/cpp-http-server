#include "media/image_io.hpp"
#include "image_layout.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

Image load_image(const std::string& path) {
    int width{}, height{}, channels{};

    // stb owns the decoded allocation until it is released with stbi_image_free().
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded_pixels{
        stbi_load(path.c_str(), &width, &height, &channels, 0), &stbi_image_free
    };

    if (!decoded_pixels) {
        throw std::runtime_error("Failed to load image: " + path);
    }
    if (channels == 2 || channels == 4) {
        throw std::runtime_error("Images with alpha channels are not supported: " + path);
    }
    if (channels != 1 && channels != 3) {
        throw std::runtime_error("Unsupported image channel count: " + path);
    }
    if (width <= 0 || height <= 0) {
        throw std::runtime_error("Image dimensions must be positive values: " + path);
    }

    const auto image_width = static_cast<std::size_t>(width);
    const auto image_height = static_cast<std::size_t>(height);
    const auto format = channels == 1 ? PixelFormat::Gray8 : PixelFormat::RGB8;
    const auto byte_count = media_detail::checked_byte_count(image_width, image_height, format);

    // Copy from the decoder into the library's owned vector once.
    std::vector<std::uint8_t> pixels(decoded_pixels.get(), decoded_pixels.get() + byte_count);
    return Image{image_width, image_height, format, std::move(pixels)};
}

void save_png(const Image& image, const std::string& path) {
    image.validate();

    const auto channels = media_detail::channel_count(image.format);
    const auto maximum_int = static_cast<std::size_t>(std::numeric_limits<int>::max());

    // stb expects dimensions and row stride to fit in an int.
    if (image.width > maximum_int / channels) {
        throw std::overflow_error("Row stride exceeds int capacity");
    }
    if (image.height > maximum_int) {
        throw std::overflow_error("Height exceeds int capacity");
    }

    const auto stride = image.width * channels;
    // The encoder adds a filter byte to each scanline and computes the
    // total scanline buffer size using int arithmetic.
    if (stride == maximum_int || image.height > maximum_int / (stride + 1)) {
        throw std::overflow_error("PNG scanline storage exceeds int capacity");
    }

    const int result = stbi_write_png(
        path.c_str(),
        static_cast<int>(image.width),
        static_cast<int>(image.height),
        static_cast<int>(channels),
        image.pixels.data(),
        static_cast<int>(stride)
    );
    if (result == 0) {
        throw std::runtime_error("Failed to save image as a png to " + path);
    }
}
