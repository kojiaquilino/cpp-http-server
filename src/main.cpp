#include "cli.hpp"
#include "media/image_io.hpp"
#include "media/pipeline.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char* argv[]) {
    try {
        if (argc < 3) {
            if (argc == 2) {
                const std::string_view argument{argv[1]};
                if (argument == "-h" || argument == "--help") {
                    std::cout << cli::usage() << '\n';
                    return 0;
                }
            }
            std::cerr << cli::usage() << '\n';
            return 1;
        }

        const std::string input_path{argv[1]};
        const std::string output_path{argv[2]};

        // Preserve the CLI's existing error priority: load the input before parsing operations.
        Image image = load_image(input_path);
        if (argc == 3) {
            std::cout << "Filepath: " << input_path << '\n'
                      << "Width: " << image.width << '\n'
                      << "Height: " << image.height << '\n'
                      << "Number of bytes: " << image.pixels.size() << '\n'
                      << "Format: " << (image.format == PixelFormat::RGB8 ? "RGB8" : "Gray8") << '\n';
        } else {
            std::vector<std::string_view> arguments;
            arguments.reserve(static_cast<std::size_t>(argc - 3));
            for (int index = 3; index < argc; ++index) {
                arguments.emplace_back(argv[index]);
            }

            const auto operations = cli::parse_operations(arguments);
            image = apply_pipeline(image, operations);
        }

        save_png(image, output_path);
        std::cout << "Saved to " << output_path << ".\n";
        return 0;
    } catch (const std::exception& error) {
        std::cout << cli::usage() << "\n\n";
        std::cerr << "ERROR: " << error.what() << "\n\n";
        return 1;
    }
}
