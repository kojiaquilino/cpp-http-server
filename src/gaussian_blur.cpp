#include "media/operations.hpp"
#include "pixel_sampling.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
    // Construct a normalized one-dimensional Gaussian kernel.
    std::vector<double> gaussian_kernel(int radius, double sigma) {
        if (radius < 0) {
            throw std::invalid_argument("radius must be a nonnegative argument");
        }
        if (radius > (std::numeric_limits<int>::max() - 1) / 2) {
            throw std::overflow_error("radius overflows beyond integer capacity");
        }
        if (!std::isfinite(sigma) || sigma <= 0.0) {
            throw std::invalid_argument("sigma must be positive and finite");
        }

        std::vector<double> weights(static_cast<std::size_t>(2 * radius + 1));
        double sum = 0.0;
        for (int offset = -radius; offset <= radius; ++offset) {
            const auto scaled = static_cast<double>(offset) / sigma;
            const auto weight = std::exp(-0.5 * scaled * scaled);
            weights[static_cast<std::size_t>(offset + radius)] = weight;
            sum += weight;
        }

        for (auto& weight : weights) {
            weight /= sum;
        }

        return weights;
    }
}

Image gaussian_blur(const Image& image, int radius, double sigma) {
    image.validate();
    if (image.format != PixelFormat::Gray8) {
        throw std::invalid_argument("Gaussian blur only supports grayscale images.");
    }

    const auto weights = gaussian_kernel(radius, sigma);
    if (radius == 0) {
        return image;
    }

    // A separable Gaussian filter applies the same 1D kernel horizontally
    // and vertically. Preserve floating-point precision between the passes.
    std::vector<double> horizontal(image.pixels.size());
    std::vector<std::uint8_t> pixels(image.pixels.size());

    for (std::size_t y = 0; y < image.height; ++y) {
        for (std::size_t x = 0; x < image.width; ++x) {
            double average = 0.0;
            for (int offset = -radius; offset <= radius; ++offset) {
                const auto index = media_detail::sample_index(image, x, y, offset, 0);
                average += image.pixels[index] * weights[static_cast<std::size_t>(offset + radius)];
            }
            horizontal[y * image.width + x] = average;
        }
    }

    for (std::size_t y = 0; y < image.height; ++y) {
        for (std::size_t x = 0; x < image.width; ++x) {
            double average = 0.0;
            for (int offset = -radius; offset <= radius; ++offset) {
                const auto index = media_detail::sample_index(image, x, y, 0, offset);
                average += horizontal[index] * weights[static_cast<std::size_t>(offset + radius)];
            }

            // Round only after the vertical pass and clamp to the 8-bit range.
            pixels[y * image.width + x] = static_cast<std::uint8_t>(
                std::clamp(average + 0.5, 0.0, 255.0)
            );
        }
    }

    return Image{image.width, image.height, image.format, std::move(pixels)};
}
