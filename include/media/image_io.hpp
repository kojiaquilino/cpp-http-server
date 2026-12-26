#pragma once

#include "media/image.hpp"

#include <string>
#include <string_view>

/// Decodes a supported image file into owned Gray8 or RGB8 pixels.
/// Throws std::runtime_error on decoding failure or unsupported channels.
Image load_image(const std::string& path);

/// Writes a valid image as PNG to an existing output directory.
/// Throws on invalid image data, encoder size limits, or I/O failure.
void save_png(const Image& image, const std::string& path);

/// Encodes an image into a PNG byte buffer.
std::string encode_png(const Image& image);

/// Decodes an image directly from an encoded byte buffer.
Image decode_image(std::string_view bytes);
