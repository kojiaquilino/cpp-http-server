# cpp-media-library

A C++20 image processing library with a command-line tool and an HTTP server.

Use the command line to apply a sequence of filters, or send an image to
the local server to get a grayscale PNG. Both use the same processing code.

For example, this command smooths an image before detecting edges.

```sh
media_demo input.jpg edges.png --grayscale --gaussian-blur 3 1.0 --sobel
```

## Features

- Grayscale conversion, thresholding, box blur, Gaussian blur, and Sobel edge detection.
- JPEG and PNG input, with PNG output to a file or in memory.
- A built-in HTTP server that parses requests, routes them to handlers, and sends responses.
- Tests for individual filters, the command-line tool, and the server.

See the [architecture guide](docs/architecture.md) for how the pieces fit together.

## Requirements

- CMake 3.23 or newer.
- A compiler and standard library supporting C++20, including `std::format`.
- A build tool compatible with the selected CMake generator.

The [stb libraries](https://github.com/nothings/stb) are included in the
repository and handle image decoding and encoding. Install Python 3 before
configuring the build to run all six tests.

## Build

Clone the repository and enter the project directory.

```sh
git clone https://github.com/kojiaquilino/cpp-media-library.git
cd cpp-media-library
```

Run the commands below from the repository root. Build files go under
`build/`, grouped by platform and configuration.

### Linux

Install CMake, GCC or Clang, and GNU Make.

```sh
cmake -S . -B build/linux/Release -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux/Release --parallel 2
./build/linux/Release/media_demo --help
```

### macOS

Install Apple's Command Line Tools with `xcode-select --install` and CMake
through Homebrew or [cmake.org](https://cmake.org/download/). The build
script defaults to Debug.

```sh
bash build.sh
./build/macos/Debug/media_demo --help
```

Use `bash build.sh Release` for a Release build in `build/macos/Release`.

### Windows

The PowerShell script targets Visual Studio 2026 with CMake's
`Visual Studio 18 2026` generator.

Install Visual Studio's C++ desktop build tools and a CMake version supporting
that generator.

```powershell
.\build.ps1
.\build\windows\Debug\media_demo.exe --help
# Release build
.\build.ps1 -Configuration Release
```

For other Visual Studio versions, configure a separate build directory with
the matching generator.

## Run the tests

Rebuild after changing the code, then run CTest from the repository root.
The HTTP loopback test starts its own server on `127.0.0.1:8080` and stops
it when it finishes. If you see `Port 8080 is already in use`, press Ctrl+C
in the terminal running `media_server`, then rerun the test.

### Full suite

```sh
# macOS
bash build.sh
ctest --test-dir build/macos/Debug --output-on-failure
```

```sh
# Linux
cmake --build build/linux/Release --parallel 2
ctest --test-dir build/linux/Release --output-on-failure
```

```powershell
# Windows
.\build.ps1
ctest --test-dir build/windows -C Debug --output-on-failure
```

### Individual tests

Use `-R` to select tests by name. For example, on macOS you can check the
image library first, then run the tests that send requests to the server.

```sh
ctest --test-dir build/macos/Debug -R '^media_unit$' --output-on-failure
ctest --test-dir build/macos/Debug -R '^http_loopback$' --output-on-failure
```

| Test | What it checks |
|---|---|
| `media_unit` | Pixel values, filter order, image validation, JPEG decoding, and PNG round trips |
| `media_cli` | Command-line arguments, output files, and error messages |
| `network_unit` | Socket ownership, data transfers, and timeouts |
| `http_unit` | Request parsing, routing, and response formatting |
| `connection_integration` | Request handling over local connections on a temporary port |
| `http_loopback` | The running server, including grayscale uploads, invalid requests, and timeouts |

For a Release build, use `build/macos/Release` on macOS or `-C Release` on Windows.

The timeout checks take about 30 seconds. Use `ctest --test-dir build/macos/Debug -N`
to list the tests without running them. If only four appear, make sure CMake
can find Python 3 and configure the build again. The two Python tests use
only the standard library. To skip building tests, configure CMake with
`-DBUILD_TESTING=OFF`.

## HTTP server

Start the server in one terminal using the command for your build.

```sh
# macOS
./build/macos/Debug/media_server
```

```sh
# Linux
./build/linux/Release/media_server
```

```powershell
# Windows
.\build\windows\Debug\media_server.exe
```

The server listens locally on `127.0.0.1:8080`. You can change the address
and port in `server/main.cpp`.

| Method | Path | Response |
|---|---|---|
| GET | `/` | `Hello :)` |
| GET | `/health` | `OK` |
| POST | `/api/images/grayscale` | Grayscale PNG with the original dimensions |

### Test the grayscale endpoint

Open a second terminal in the repository root. Check that the server is
running, then upload the sample JPEG included in `test/`.

```sh
# macOS or Linux
curl -i http://127.0.0.1:8080/health
mkdir -p output
curl -f -D - -H "Content-Type: image/jpeg" -H "Expect:" \
  --data-binary @test/IMG_5618.jpeg \
  http://127.0.0.1:8080/api/images/grayscale \
  --output output/grayscale.png
```

```powershell
# Windows
curl.exe -i http://127.0.0.1:8080/health
New-Item -ItemType Directory -Force output
curl.exe -f -D - -H "Content-Type: image/jpeg" -H "Expect:" --data-binary "@test/IMG_5618.jpeg" http://127.0.0.1:8080/api/images/grayscale --output output/grayscale.png
```

You should see `200 OK` and `Content-Type: image/png`. Open
`output/grayscale.png` to check the result. The server processes the image
in memory and curl saves the response to disk.

`--data-binary` sends the image bytes as the entire request body. For a PNG,
use `Content-Type: image/png`. The empty `Expect:` header tells curl to skip
the `100-continue` handshake it may request for large uploads.

To compare the result with the CLI, process the same file locally. On
macOS, run the following commands. On Linux, use `build/linux/Release`.

```sh
./build/macos/Debug/media_demo test/IMG_5618.jpeg output/grayscale-cli.png --grayscale
cmp output/grayscale.png output/grayscale-cli.png
```

`cmp` exits silently when the files match. In PowerShell, use the Windows
executable and compare the two hashes.

```powershell
.\build\windows\Debug\media_demo.exe test/IMG_5618.jpeg output/grayscale-cli.png --grayscale
Get-FileHash output/grayscale.png, output/grayscale-cli.png
```

### Upload limits and errors

The server accepts up to 12 MiB of image data per request. A compressed
file can expand considerably in memory, so the decoder also checks that
width × height is at most 16,000,000 pixels. For example, a 4000 × 4000
image fits the pixel limit. This check applies to in-memory decoding.
The CLI loads images from disk.

| Status | Cause |
|---|---|
| `400 Bad Request` | Missing or empty image body |
| `405 Method Not Allowed` | Using GET on the grayscale endpoint |
| `413 Content Too Large` | Request body or pixel count exceeds its limit |
| `417 Expectation Failed` | Request includes an `Expect` header |
| `422 Unprocessable Content` | Image decoding failed, including images with an alpha channel |

To check error handling, send a short string in place of an image.
The server should return `422` with a plain-text message. Use `curl.exe` in PowerShell.

```sh
curl -i -H "Content-Type: image/jpeg" --data-binary "invalid" http://127.0.0.1:8080/api/images/grayscale
```

The server handles one request at a time and closes the connection after
each response. See [HTTP limits](docs/architecture.md#http-limits) for
request formatting and timeout details.

## Command-line usage

```text
media_demo <input-image> <output.png> [operations...]
media_demo --help
media_demo -h
```

Operations execute from left to right. Each operation processes the result
of the previous operation. Without operations, the application loads the
image and saves its decoded pixels as PNG.

The examples below use the Linux executable path. Substitute
`./build/macos/Debug/media_demo` on macOS after running the default build script or `.\build\windows\Debug\media_demo.exe` on Windows.

### Examples

#### Convert an image to PNG

```sh
./build/linux/Release/media_demo input.jpg output.png
```

#### Convert to grayscale

```sh
./build/linux/Release/media_demo input.jpg gray.png --grayscale
```

#### Apply thresholding

```sh
./build/linux/Release/media_demo input.jpg binary.png --grayscale --threshold 128
```

#### Apply box blur

```sh
./build/linux/Release/media_demo input.jpg blurred.png --grayscale --box-blur
```

#### Apply Gaussian blur

```sh
./build/linux/Release/media_demo input.jpg gaussian.png --grayscale --gaussian-blur 3 1.0
```

#### Smooth an image and detect edges

```sh
./build/linux/Release/media_demo input.jpg edges.png --grayscale --gaussian-blur 3 1.0 --sobel
```

### Operations

| Option | Required input | Parameters |
|---|---|---|
| `--grayscale` | RGB8 or Gray8 | None |
| `--threshold <cutoff>` | Gray8 | Integer cutoff from `0` to `255` |
| `--box-blur` | Gray8 | None |
| `--gaussian-blur <radius> <sigma>` | Gray8 | Nonnegative integer radius and positive, finite sigma |
| `--sobel` | Gray8 | None |

For RGB input, use `--grayscale` before grayscale-only operations.
Gray8 input can be processed directly. Applying `--grayscale` to Gray8 input
returns the image unmodified.

Operations may be repeated when their format requirements remain satisfied.
An incompatible operation stops the pipeline without saving an intermediate
result.

### Paths and exit codes

- The output directory must already exist.
- Relative paths are resolved from the terminal's current working directory.
- Paths containing spaces must be quoted.
- Output is always PNG. Use a `.png` extension.
- Successful processing and help return `0`.
- Invalid arguments, incompatible operations, and I/O failures return a
  nonzero exit code.
- Errors are written to standard error.

## Processing details

### Image representation

| Format | Channels | Storage |
|---|---|---|
| Gray8 | One grayscale channel | One byte per pixel |
| RGB8 | Red, green, blue | Three bytes per pixel |

Pixels use unsigned 8-bit channel values from `0` to `255`, stored in
row-major order with tightly packed rows. Grayscale input remains Gray8.
Color input is loaded as RGB8. Alpha-channel input is rejected.

### Algorithms

| Operation | Behavior |
|---|---|
| Grayscale | Uses `(299R + 587G + 114B + 500) / 1000` for integer rounding. |
| Threshold | Values below the cutoff become `0`. Values at or above it become `255`. |
| Box blur | Computes a rounded uniform average over a 3×3 neighborhood. |
| Gaussian blur | Applies a normalized one-dimensional kernel in horizontal and vertical passes, retaining floating-point intermediates. |
| Sobel | Computes horizontal and vertical gradients, then rounds and clamps their Euclidean magnitude to `0–255`. |

Blur and Sobel operations replicate the nearest edge pixel for
out-of-bounds samples.

Gaussian radius controls the neighborhood size and sigma controls the spread of
the weights. A radius around three times sigma is a useful starting point.
Radius `0` leaves pixels unchanged.

Sobel produces dark output in constant regions and brighter output at
stronger edges. Large magnitudes saturate at white. Gaussian blur can be
applied before Sobel to reduce responses to noise and fine texture.

PNG encoding is lossless relative to the processed pixel data. Converting
a JPEG does not restore information lost through JPEG compression.

## C++ API

Individual operations are declared in `media/operations.hpp`. Ordered chains
are declared in `media/pipeline.hpp`.

```cpp
#include "media/image_io.hpp"
#include "media/pipeline.hpp"

#include <exception>
#include <iostream>
#include <vector>

int main() {
    try {
        Image input = load_image("input.jpg");

        std::vector<image::Operation> operations{
            image::GrayscaleOperation{},
            image::GaussianBlurOperation{3, 1.0},
            image::SobelOperation{}
        };

        Image output = apply_pipeline(input, operations);
        save_png(output, "edges.png");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
```

`apply_pipeline` preserves the original image and returns a new image.
An empty chain returns an independent copy. Invalid image data, parameters,
or operation ordering raise exceptions.

For in-memory processing, `decode_image(bytes)` reads encoded bytes from a
`std::string_view` and `encode_png(output)` returns a `std::string` containing
the PNG bytes. Use the string's size when sending binary data, since a PNG
can contain zero bytes.

Within the project's CMake build, link callers against `media_core` for
processing or `media_io` for processing with image loading and saving.

## Project structure

```text
include/media/   Public media library headers
src/             Media library implementations and CLI
server/http/     Request parsing, responses, and routing
server/net/      Socket ownership, platform networking, and byte I/O
server/app/      Connection handling and routes for general and image requests
server/main.cpp  HTTP server application
test/            Sample JPEG
tests/           Media, CLI, HTTP, and networking tests
third_party/stb/ Image decoding and encoding dependencies
docs/            Architecture guide
```

## Current scope

The server exposes grayscale conversion. The CLI and C++ library support
all five operations and can combine them in a single pipeline. Processing
runs sequentially on the CPU.

Planned extensions include a browser interface, configurable processing
pipelines over HTTP, parallel CPU and CUDA processing, resizing, restoration,
and video processing.
