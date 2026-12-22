#include "media/image.hpp"
#include "media/image_io.hpp"
#include "media/operations.hpp"
#include "media/pipeline.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
    void require(bool condition, std::string_view message) {
        if (!condition) {
            throw std::runtime_error{std::string{message}};
        }
    }

    template <typename Exception, typename Function>
    void expect_exception(Function action, std::string_view message) {
        try {
            action();
        } catch (const Exception&) {
            return;
        }
        throw std::runtime_error{std::string{message}};
    }

    void require_pixels(const Image& image, std::size_t width, std::size_t height,
                        PixelFormat format, const std::vector<std::uint8_t>& pixels) {
        image.validate();
        require(image.width == width && image.height == height, "Image dimensions changed");
        require(image.format == format, "Image format changed");
        require(image.pixels == pixels, "Unexpected output pixels");
    }

    void test_image_validation() {
        const auto maximum = std::numeric_limits<std::size_t>::max();
        expect_exception<std::invalid_argument>([] { Image image{0, 1, PixelFormat::Gray8, {}}; }, "Zero width accepted");
        expect_exception<std::invalid_argument>([] { Image image{1, 0, PixelFormat::Gray8, {}}; }, "Zero height accepted");
        expect_exception<std::invalid_argument>([] { Image image{1, 1, static_cast<PixelFormat>(99), {0}}; }, "Invalid format accepted");
        expect_exception<std::invalid_argument>([] { Image image{1, 1, PixelFormat::RGB8, {0}}; }, "Short storage accepted");
        expect_exception<std::invalid_argument>([] { Image image{1, 1, PixelFormat::Gray8, {0, 1}}; }, "Extra storage accepted");
        expect_exception<std::overflow_error>([&] { Image image{maximum, 2, PixelFormat::Gray8, {}}; }, "Pixel count overflow accepted");
        expect_exception<std::overflow_error>([&] { Image image{maximum, 1, PixelFormat::RGB8, {}}; }, "Byte count overflow accepted");

        const std::vector<std::uint8_t> source{12, 34};
        Image image{2, 1, PixelFormat::Gray8, source};
        image.pixels[0] = 99;
        require(source[0] == 12, "Image must own an independent pixel buffer");
        Image copy = image;
        copy.pixels[0] = 1;
        require(image.pixels[0] == 99, "Image copy shares pixel storage");

        std::vector<std::uint8_t> transferable{10, 20};
        const auto* storage = transferable.data();
        const Image moved{2, 1, PixelFormat::Gray8, std::move(transferable)};
        require(moved.pixels.data() == storage, "Moving a vector should transfer its storage");
        require_pixels(moved, 2, 1, PixelFormat::Gray8, {10, 20});

        image.pixels.pop_back();
        expect_exception<std::invalid_argument>([&] { image.validate(); }, "Changed storage was not validated");
        expect_exception<std::invalid_argument>([&] { box_blur(image); }, "Filter accepted an invalid image");
    }

    void test_color_and_threshold() {
        const Image rgb{3, 1, PixelFormat::RGB8, {255, 0, 0, 0, 255, 0, 0, 0, 255}};
        const auto gray = to_grayscale(rgb);
        require_pixels(gray, 3, 1, PixelFormat::Gray8, {76, 150, 29});
        require_pixels(to_grayscale(gray), 3, 1, PixelFormat::Gray8, {76, 150, 29});
        require_pixels(rgb, 3, 1, PixelFormat::RGB8, {255, 0, 0, 0, 255, 0, 0, 0, 255});

        Image image{5, 1, PixelFormat::Gray8, {0, 127, 128, 129, 255}};
        threshold(image, 128);
        require_pixels(image, 5, 1, PixelFormat::Gray8, {0, 0, 255, 255, 255});
        threshold(image, 0);
        require_pixels(image, 5, 1, PixelFormat::Gray8, {255, 255, 255, 255, 255});
        Image max_cutoff{2, 1, PixelFormat::Gray8, {254, 255}};
        threshold(max_cutoff, 255);
        require_pixels(max_cutoff, 2, 1, PixelFormat::Gray8, {0, 255});

        Image color = rgb;
        expect_exception<std::invalid_argument>([&] { threshold(color, 128); }, "Threshold accepted RGB input");
        expect_exception<std::invalid_argument>([&] { box_blur(rgb); }, "Box blur accepted RGB input");
        expect_exception<std::invalid_argument>([&] { gaussian_blur(rgb, 1, 1.0); }, "Gaussian blur accepted RGB input");
        expect_exception<std::invalid_argument>([&] { sobel(rgb); }, "Sobel accepted RGB input");
    }

    void test_filters() {
        // Small, asymmetric fixtures record the pre-refactor results, including borders.
        const Image grid{3, 2, PixelFormat::Gray8, {0, 10, 50, 100, 150, 200}};
        require_pixels(box_blur(grid), 3, 2, PixelFormat::Gray8, {41, 63, 86, 79, 107, 134});
        require_pixels(gaussian_blur(grid, 1, 1.0), 3, 2, PixelFormat::Gray8, {33, 54, 79, 83, 114, 146});
        require_pixels(gaussian_blur(grid, 3, 1.2), 3, 2, PixelFormat::Gray8, {45, 63, 83, 83, 107, 131});
        require_pixels(gaussian_blur(grid, 0, 1.0), 3, 2, PixelFormat::Gray8, grid.pixels);
        require_pixels(sobel(grid), 3, 2, PixelFormat::Gray8, {255, 255, 255, 255, 255, 255});
        const Image low{3, 2, PixelFormat::Gray8, {0, 1, 2, 3, 4, 5}};
        require_pixels(sobel(low), 3, 2, PixelFormat::Gray8, {13, 14, 13, 13, 14, 13});

        const Image single{1, 1, PixelFormat::Gray8, {91}};
        require_pixels(box_blur(single), 1, 1, PixelFormat::Gray8, {91});
        require_pixels(gaussian_blur(single, 4, 1.0), 1, 1, PixelFormat::Gray8, {91});
        require_pixels(sobel(single), 1, 1, PixelFormat::Gray8, {0});

        for (const auto& image : {Image{3, 1, PixelFormat::Gray8, {0, 90, 180}},
                                  Image{1, 3, PixelFormat::Gray8, {0, 90, 180}}}) {
            require_pixels(box_blur(image), image.width, image.height, PixelFormat::Gray8, {30, 90, 150});
            require_pixels(gaussian_blur(image, 2, 1.0), image.width, image.height, PixelFormat::Gray8, {32, 90, 148});
            require_pixels(sobel(image), image.width, image.height, PixelFormat::Gray8, {255, 255, 255});
        }

        expect_exception<std::invalid_argument>([&] { gaussian_blur(grid, -1, 1.0); }, "Negative radius accepted");
        expect_exception<std::overflow_error>([&] { gaussian_blur(grid, std::numeric_limits<int>::max(), 1.0); }, "Radius overflow accepted");
        for (const double sigma : {0.0, -1.0, std::numeric_limits<double>::infinity(),
                                  std::numeric_limits<double>::quiet_NaN()}) {
            expect_exception<std::invalid_argument>([&] { gaussian_blur(grid, 1, sigma); }, "Invalid sigma accepted");
        }
    }

    void test_pipeline() {
        const Image grid{3, 2, PixelFormat::Gray8, {0, 10, 50, 100, 150, 200}};
        const auto blurred_then_thresholded = apply_pipeline(grid, {BoxBlurOperation{}, ThresholdOperation{100}});
        require_pixels(blurred_then_thresholded, 3, 2, PixelFormat::Gray8, {0, 0, 0, 0, 255, 255});
        const auto thresholded_then_blurred = apply_pipeline(grid, {ThresholdOperation{100}, BoxBlurOperation{}});
        require_pixels(thresholded_then_blurred, 3, 2, PixelFormat::Gray8, {85, 85, 85, 170, 170, 170});

        auto copy = apply_pipeline(grid, {});
        require_pixels(copy, 3, 2, PixelFormat::Gray8, grid.pixels);
        copy.pixels[0] = 255;
        require_pixels(grid, 3, 2, PixelFormat::Gray8, {0, 10, 50, 100, 150, 200});
        const Image rgb{1, 1, PixelFormat::RGB8, {255, 0, 0}};
        require_pixels(apply_pipeline(rgb, {GrayscaleOperation{}, GaussianBlurOperation{1, 1.0}, SobelOperation{}}),
                       1, 1, PixelFormat::Gray8, {0});
        expect_exception<std::invalid_argument>([&] { apply_pipeline(rgb, {BoxBlurOperation{}, GrayscaleOperation{}}); },
                                                "Incompatible operation order accepted");
    }

    void test_image_io() {
        struct TempDirectory {
            std::filesystem::path path;
            ~TempDirectory() {
                std::error_code error;
                std::filesystem::remove_all(path, error);
            }
        };

        const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto path = std::filesystem::temp_directory_path() / ("media-tests-" + std::to_string(suffix));
        require(std::filesystem::create_directory(path), "Could not create temporary test directory");
        const TempDirectory directory{path};

        const auto png = (directory.path / "round trip.png").string();
        for (const auto& image : {Image{2, 2, PixelFormat::Gray8, {0, 40, 120, 255}},
                                  Image{2, 1, PixelFormat::RGB8, {10, 20, 30, 50, 60, 70}}}) {
            save_png(image, png);
            require_pixels(load_image(png), image.width, image.height, image.format, image.pixels);
        }

        expect_exception<std::runtime_error>([&] { load_image((path / "missing.png").string()); }, "Missing input accepted");
        const Image gray{1, 1, PixelFormat::Gray8, {0}};
        expect_exception<std::runtime_error>([&] { save_png(gray, (path / "missing" / "output.png").string()); },
                                              "Missing output directory accepted");
        Image invalid = gray;
        invalid.pixels.clear();
        expect_exception<std::invalid_argument>([&] { save_png(invalid, png); }, "Invalid image was saved");
    }
}

int main() {
    try {
        test_image_validation();
        test_color_and_threshold();
        test_filters();
        test_pipeline();
        test_image_io();
        std::cout << "Media regression tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
