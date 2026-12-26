#include "media/image_io.hpp"
#include "image_layout.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <exception>
#include <memory>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
    using DecodedPixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

    // Creates an Image struct from the existing metadata and decoded image pixels
    Image make_image(
        const DecodedPixels& decoded_pixels,
        int width,
        int height,
        int channels,
        const std::string& source
    ) {
        if (!decoded_pixels) {
            throw std::runtime_error("Failed to load image: " + source);
        }
        if (channels == 2 || channels == 4) {
            throw std::runtime_error(
                "Images with alpha channels are not supported: " + source
            );
        }
        if (channels != 1 && channels != 3) {
            throw std::runtime_error(
                "Unsupported image channel count: " + source
            );
        }
        if (width <= 0 || height <= 0) {
            throw std::runtime_error(
                "Image dimensions must be positive values: " + source
            );
        }

        const auto image_width = static_cast<std::size_t>(width);
        const auto image_height = static_cast<std::size_t>(height);
        const auto format = channels == 1
            ? PixelFormat::Gray8
            : PixelFormat::RGB8;

        const auto byte_count = media_detail::checked_byte_count(
            image_width, image_height, format
        );

        // Copy from the decoder into the library's owned vector once.
        std::vector<std::uint8_t> pixels(
            decoded_pixels.get(),
            decoded_pixels.get() + byte_count
        );

        return Image{image_width, image_height, format, std::move(pixels)};
    }


    struct PngLayout {
        int width;
        int height;
        int channels;
        int stride;
    };

    
    // Validates the image and returns metadata for PNG encoding.
    PngLayout checked_png_layout(const Image& image) {
        image.validate();

        const auto channels = media_detail::channel_count(image.format);
        const auto maximum_int = static_cast<std::size_t>(
            std::numeric_limits<int>::max()
        );

        // stb expects dimensions and row stride to fit in an int.
        if (image.width > maximum_int / channels) {
            throw std::overflow_error("Row stride exceeds int capacity");
        }
        if (image.height > maximum_int) {
            throw std::overflow_error("Height exceeds int capacity");
        }

        const auto stride = image.width * channels;

        // The encoder adds a filter byte to each scanline and computes
        // the total scanline buffer size using int arithmetic.
        if (stride == maximum_int ||
            image.height > maximum_int / (stride + 1)) {
            throw std::overflow_error("PNG scanline storage exceeds int capacity");
        }

        return {
            static_cast<int>(image.width),
            static_cast<int>(image.height),
            static_cast<int>(channels),
            static_cast<int>(stride)
        };
    }


    // Stores encoded bytes and any encountered errors when encoding an image
    struct PngOutput {
        std::string bytes;
        std::exception_ptr error;
    };

    // Callback function for stb to call to copy encoded PNG bytes into output string
    void write_png_bytes(void* context, void* data, int size) noexcept {
        auto& output = *static_cast<PngOutput*>(context);

        try {
            output.bytes.append(
                static_cast<const char*>(data),
                static_cast<std::size_t>(size)
            );
        } catch (...) {
            // Let stb free its temporary PNG buffer before propagating the error.
            output.error = std::current_exception();
        }
    }
}


Image load_image(const std::string& path) {
    int width{}, height{}, channels{};

    DecodedPixels decoded_pixels{
        stbi_load(path.c_str(), &width, &height, &channels, 0),
        &stbi_image_free
    };

    return make_image(decoded_pixels, width, height, channels, path);
}


void save_png(const Image& image, const std::string& path) {
    const auto layout = checked_png_layout(image);

    const int result = stbi_write_png(
        path.c_str(),
        layout.width,
        layout.height,
        layout.channels,
        image.pixels.data(),
        layout.stride
    );

    if (result == 0) {
        throw std::runtime_error("Failed to save image as a png to " + path);
    }
}


std::string encode_png(const Image& image) {
    const auto layout = checked_png_layout(image);
    PngOutput output;

    const int result = stbi_write_png_to_func(
        write_png_bytes, &output, layout.width, layout.height, layout.channels,
        image.pixels.data(), layout.stride
    );

    if (output.error) {
        std::rethrow_exception(output.error);
    }
    if (result == 0) {
        throw std::runtime_error("Failed to encode image as PNG");
    }

    return std::move(output.bytes);
}


Image decode_image(std::string_view bytes) {
    if (bytes.empty() || !std::in_range<int>(bytes.size())) {
        throw std::invalid_argument("Invalid image buffer size");
    }

    constexpr int max_pixels = 16'000'000;
    const auto* data = reinterpret_cast<const stbi_uc*>(bytes.data());
    const auto size = static_cast<int>(bytes.size());
    int width{}, height{}, channels{};

    if (!stbi_info_from_memory(data, size, &width, &height, &channels) ||
        width <= 0 || height <= 0) {
        throw std::runtime_error("Invalid image header");
    }

     if (width > max_pixels / height) {
        throw std::length_error("Image exceeds the 16 megapixel limit");
    }

    DecodedPixels decoded_pixels{
        stbi_load_from_memory(data, size, &width, &height, &channels, 0),
        &stbi_image_free
    };

    return make_image(decoded_pixels, width, height, channels, "memory buffer");
}
