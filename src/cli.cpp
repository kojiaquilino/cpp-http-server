#include "cli.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>

namespace {
    constexpr std::string_view usage_text = R"(
Usage:
    media_demo <input-image> <output.png> [operations...]
    media_demo --help
    media_demo -h

Load a PNG/JPEG image, apply operations from left to right,
and save the result as PNG. Without operations, copy the image.

Operations:
    --grayscale
        Convert RGB input to grayscale.
        Gray8 input is copied unchanged.

    --threshold <cutoff>
        Set pixels below cutoff to 0; all others to 255.
        Cutoff must be an integer from 0 to 255.
        Requires grayscale input.

    --box-blur
        Apply a fixed 3x3 box blur.
        Requires grayscale input.

    --gaussian-blur <radius> <sigma>
        Apply Gaussian blur using horizontal and vertical passes.
        Radius must be a nonnegative integer.
        Sigma must be positive and finite.
        Radius 0 leaves pixels unchanged.
        A radius around 3 times sigma is a useful starting point.
        Requires grayscale input.

    --sobel
        Detect edges using Sobel gradient magnitude.
        Flat areas appear black; stronger edges appear brighter.
        Magnitudes are rounded and clamped to 0-255.
        Requires grayscale input.

Options:
    --help, -h
        Show this help message.

Examples:
    media_demo input.jpg copy.png
    media_demo input.jpg gray.png --grayscale
    media_demo input.jpg binary.png --grayscale --threshold 128
    media_demo input.jpg blurred.png --grayscale --box-blur
    media_demo input.jpg gaussian.png --grayscale --gaussian-blur 3 1.0
    media_demo input.jpg edges.png --grayscale --sobel
    media_demo input.jpg smooth-edges.png --grayscale --gaussian-blur 3 1.0 --sobel

Notes:
    - For RGB input, use --grayscale before grayscale-only operations.
    - Grayscale input can be processed directly.
    - Blur and Sobel operations replicate the nearest edge pixel
      when sampling outside the image.
    - Operations execute in the order supplied and may be repeated
      when their input-format requirements are satisfied.
    - Output is always PNG. Use a .png extension.
    - The output directory must already exist.
)";
}

namespace cli {
    std::string_view usage() noexcept {
        return usage_text;
    }

    std::vector<image::Operation> parse_operations(std::span<const std::string_view> arguments) {
        std::vector<image::Operation> operations;
        std::size_t index = 0;

        while (index < arguments.size()) {
            const auto option = arguments[index++];
            if (option == "--grayscale") {
                operations.emplace_back(image::GrayscaleOperation{});
            } else if (option == "--box-blur") {
                operations.emplace_back(image::BoxBlurOperation{});
            } else if (option == "--sobel") {
                operations.emplace_back(image::SobelOperation{});
            } else if (option == "--threshold") {
                if (index == arguments.size()) {
                    throw std::invalid_argument("\"--threshold\" requires a grayscale cutoff parameter from 0-255");
                }

                const std::string text{arguments[index++]};
                std::size_t parsed = 0;
                const int value = std::stoi(text, &parsed);
                if (parsed != text.size() || value < 0 || value > 255) {
                    throw std::invalid_argument("Cutoff must be an integer from 0-255");
                }

                operations.emplace_back(image::ThresholdOperation{static_cast<std::uint8_t>(value)});
            } else if (option == "--gaussian-blur") {
                if (arguments.size() - index < 2) {
                    throw std::invalid_argument("\"--gaussian-blur\" requires a supplied radius and sigma argument");
                }

                const std::string radius_text{arguments[index++]};
                const std::string sigma_text{arguments[index++]};
                std::size_t parsed_radius = 0;
                std::size_t parsed_sigma = 0;
                const int radius = std::stoi(radius_text, &parsed_radius);
                const double sigma = std::stod(sigma_text, &parsed_sigma);

                // Require full numeric tokens. The filter validates radius and sigma.
                if (parsed_radius != radius_text.size()) {
                    throw std::invalid_argument("Radius must be a nonnegative integer");
                }
                if (parsed_sigma != sigma_text.size()) {
                    throw std::invalid_argument("Sigma must be supplied as a decimal value");
                }

                operations.emplace_back(image::GaussianBlurOperation{radius, sigma});
            } else {
                throw std::invalid_argument("Unsupported argument: " + std::string{option});
            }
        }

        return operations;
    }
}
