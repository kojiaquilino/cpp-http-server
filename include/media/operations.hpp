#pragma once

#include "media/image.hpp"

/// Converts a Gray8 image to black and white in place.
void threshold(Image& image, std::uint8_t cutoff);

/// Returns a Gray8 copy using weighted RGB luminance. Gray8 input is copied unchanged.
Image to_grayscale(const Image& image);

/// Returns a 3x3 uniform blur of a Gray8 image, replicating edge pixels.
Image box_blur(const Image& image);

/// Returns a separable Gaussian blur of a Gray8 image.
/// Requires a nonnegative radius and positive, finite sigma. Radius zero copies the input.
Image gaussian_blur(const Image& image, int radius, double sigma);

/// Returns the clamped Sobel gradient magnitude of a Gray8 image.
Image sobel(const Image& image);
