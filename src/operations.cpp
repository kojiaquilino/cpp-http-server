#include "media/operations.hpp"
#include "pixel_sampling.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
    constexpr int sobel_x[3][3]{
        {-1,  0,  1},
        {-2,  0,  2},
        {-1,  0,  1}
    };

    constexpr int sobel_y[3][3]{
        {-1, -2, -1},
        { 0,  0,  0},
        { 1,  2,  1}
    };
}

void threshold(Image& image, std::uint8_t cutoff) {
    image.validate();
    if (image.format != PixelFormat::Gray8) {
        throw std::invalid_argument("Grayscale thresholding only supports grayscale images.");
    }

    for (auto& pixel : image.pixels) {
        pixel = pixel < cutoff ? 0 : 255;
    }
}

Image to_grayscale(const Image& image) {
    image.validate();
    if (image.format == PixelFormat::Gray8) {
        return image;
    }

    std::vector<std::uint8_t> pixels(image.pixels.size() / 3);
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        const auto r = image.pixels[3 * i];
        const auto g = image.pixels[3 * i + 1];
        const auto b = image.pixels[3 * i + 2];

        // Approximate luminance using integer weights; adding 500 rounds the result.
        pixels[i] = static_cast<std::uint8_t>((299 * r + 587 * g + 114 * b + 500) / 1000);
    }

    return Image{image.width, image.height, PixelFormat::Gray8, std::move(pixels)};
}

Image box_blur(const Image& image) {
    image.validate();
    if (image.format != PixelFormat::Gray8) {
        throw std::invalid_argument("Box blur only supports grayscale images.");
    }

    std::vector<std::uint8_t> pixels(image.pixels.size());
    for (std::size_t y = 0; y < image.height; ++y) {
        for (std::size_t x = 0; x < image.width; ++x) {
            int sum = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    sum += image.pixels[media_detail::sample_index(image, x, y, dx, dy)];
                }
            }

            // Round the uniform average of the nine samples.
            pixels[y * image.width + x] = static_cast<std::uint8_t>((sum + 4) / 9);
        }
    }

    return Image{image.width, image.height, image.format, std::move(pixels)};
}

Image sobel(const Image& image) {
    image.validate();
    if (image.format != PixelFormat::Gray8) {
        throw std::invalid_argument("Sobel edge detection only supports grayscale images.");
    }

    std::vector<std::uint8_t> pixels(image.pixels.size());
    for (std::size_t y = 0; y < image.height; ++y) {
        for (std::size_t x = 0; x < image.width; ++x) {
            int gx = 0;
            int gy = 0;

            // Apply both 3x3 gradient kernels to the same neighborhood.
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const auto pixel = image.pixels[media_detail::sample_index(image, x, y, dx, dy)];
                    gx += sobel_x[dy + 1][dx + 1] * pixel;
                    gy += sobel_y[dy + 1][dx + 1] * pixel;
                }
            }

            const auto magnitude = std::hypot(gx, gy);
            pixels[y * image.width + x] = static_cast<std::uint8_t>(
                std::clamp(std::round(magnitude), 0.0, 255.0)
            );
        }
    }

    return Image{image.width, image.height, image.format, std::move(pixels)};
}
