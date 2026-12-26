# Project architecture

The command-line tool and the HTTP server use the same image processing
library. The CLI reads a file and builds a pipeline from command-line
arguments. The server reads the image from a request and the route handler
chooses the operations.

```text
media_server
    |
    +-- server_application
            |
            +-- server_net    (connections and byte transfers)
            +-- server_http   (parsing, routing, and responses)
            +-- media_io      (image decoding and PNG encoding)
                    |
                    +-- media_core (pixels, filters, and pipelines)

media_demo --> media_io --> media_core
```

The application layer connects the HTTP and networking libraries. This
lets the HTTP tests parse requests and exercise the router directly from
memory. The image library can also run independently of either executable.

## Server

`server/main.cpp` registers the general and image routes, then accepts
connections one at a time. Each connection carries one request and response.

### Processing a grayscale upload

1. The router matches `POST /api/images/grayscale` to `grayscale()` in
   `server/app/routes/image.cpp`.
2. The handler passes a single `image::GrayscaleOperation` to `process_image()`.
3. `decode_upload()` checks the request body and passes its bytes to
   `decode_image()`. The decoder reads the image header to determine the
   dimensions and format. The handler accepts the file bytes directly,
   so a multipart upload would include extra data the decoder cannot read.
4. `apply_pipeline()` converts RGB pixels to grayscale. Grayscale input
   keeps its original pixel values.
5. `encode_png()` returns the PNG bytes in a string. The handler returns
   them in a `200 OK` response with `Content-Type: image/png`.

The handler returns 400 for an empty upload, 413 for an image over the
pixel limit, and 422 for a decoding failure. Only the decoding step maps
these exceptions to client errors. A failure while applying a filter or
encoding the PNG results in a 500 response.

### HTTP limits

The server accepts HTTP/1.1 requests with a valid `Host` header and supports
GET and POST. It uses `Content-Length` to read the body and assumes an empty
body when the header is absent. It rejects `Transfer-Encoding` and `Expect`.
Connections use plain TCP.

| Limit | Value |
|---|---|
| Request line, excluding the line ending | 4,094 bytes |
| Headers, including the request line and final blank line | 20 KiB |
| Request body | 12 MiB |
| Decoded image size for in-memory input | 16,000,000 pixels |
| Time to receive the entire request | 10 seconds |
| Time to send the response | 10 seconds |

The receive deadline covers both headers and body. The send deadline
starts after processing, so neither deadline limits time spent filtering
an image.

### Networking

- `server/net/platform.hpp` defines native socket handles and interprets
  socket errors on each platform.
- `server/net/socket.hpp` defines the move-only owner of a socket handle.
  Moving transfers ownership, and destruction releases the handle.
- `server/net/network.hpp` declares listener operations, bounded reads,
  complete writes and transport errors.

Before each socket operation, networking calculates the time remaining
until its deadline and configures the socket timeout. Interrupted calls
retry using the original deadline. A zero-byte read indicates that the
peer closed its sending end.

### The lifecycle of an HTTP request

1. `main()` accepts a connection and calls `handle_connection()` in
   `server/app/connection.cpp`.
2. The connection handler creates a ten-second receive deadline and reads
   bytes through `net::receive_some()`.
3. `find_request_head_end()` checks accumulated bytes for the header
   terminator and enforces request-line and header size limits.
4. `parse_request_head()` validates the request line, headers, Host, and
   body framing. It returns an owned `RequestHead` containing the declared
   body length.
5. The connection handler collects that many body bytes, including any
   already received with the headers. It passes the original deadline to
   every read. `complete_request()` constructs an owned `Request`.
6. The router selects a handler by path and method, ignoring the query
   string for route matching. The handler receives the full original
   request and returns a `Response`.
7. `serialize_response()` validates and formats the response, including
   a byte-based Content-Length. The connection handler sends it using
   `net::send_all()` with a separate ten-second deadline.
8. The connection handler shuts down the sending half of the socket and
   briefly drains unread bytes. The socket owner in `main()` releases the
   connection at the end of the iteration.

HTTP parsing lives in `server/http/`. The request line parser validates
method, target and version. Header parsing handles individual field
syntax, while request header validation handles framing and duplicates.
Host validation handles hostnames, IP addresses and optional ports.
The parsing functions take temporary `std::string_view` values, then
copy fields into owned strings so the resulting request can outlive the
receive buffer.

### Errors and connection closure

Parsing functions throw `HTTPError` with a status code and message.
Transport operations throw `net::SocketError` for socket failures or its
derived timeout exceptions. The application converts receive timeouts
into 408 responses. An empty connection or a fatal transport error ends
the request without an HTTP response.

The application catches HTTP errors and constructs plain-text responses.
Unexpected handler failures become 500 responses. If response
serialization fails, it attempts a simple 500 response instead.

Closing a TCP connection with unread input may cause a reset that
interrupts response delivery. After sending a response, the server
half-closes its sending end and drains at most 64 KiB or 250 milliseconds
of unread data. These bounds prevent a client from delaying the next
connection indefinitely. They also mean a reset can still occur with
more data in flight or if a client continues sending beyond the drain limit.

### Adding a route

Group related handlers in `server/app/routes/`. For example, `general.cpp`
defines the handlers for the home page and health check and registers
them together.

```cpp
namespace routes {
    void register_general_routes(Router& router) {
        router.register_handler("GET", "/", home);
        router.register_handler("GET", "/health", health_check);
    }
}
```

For another general route, define a function with the signature
`Response handler(const Request&)` in the file's anonymous namespace and
add a registration to `register_general_routes()`. Each method and path
pair must be unique.

For a new group, declare its registration function in a header, add the
source file to `server_application` in `CMakeLists.txt`, and call the
function from `server/main.cpp` before the accept loop. Add a request to
`tests/http_loopback.py` to check the route through the running server.

Each path has an ordered collection of method-handler entries. An unknown
path returns 404. A path that exists with a different supported method
returns 405 with an Allow header in registration order. An unsupported
request method is rejected during parsing.

The application calls the registered handler directly, so a callable
that owns state retains that state across requests. The current server
dispatches sequentially. Future concurrent request handling will need
to consider the synchronization requirements of stateful handlers.

## Image processing library

Link against `media_core` to work with images and filters. Link against
`media_io` for file or memory input and PNG output. It brings in
`media_core` as a public dependency.

### Representation and ownership

An `Image` owns its pixels through a `std::vector<std::uint8_t>`. The
format determines the number of bytes per pixel. Gray8 uses one byte and
RGB8 uses three. Rows are stored contiguously, so a Gray8 pixel at `(x, y)`
has index `y * width + x`.

The helpers in `src/image_layout.hpp` and `src/image.cpp` check the
format, dimensions, and byte-count arithmetic. Both image validation and
file decoding use the same calculations. Public operations validate their
input because callers can modify the public fields of an `Image`.

An image constructed from an existing vector copies its contents.
Passing an rvalue vector transfers the allocation.

```cpp
std::vector<std::uint8_t> pixels{0, 128, 255};
Image image{3, 1, PixelFormat::Gray8, std::move(pixels)};
```

The vector's own copy, move and destruction behavior manages the memory.
`Image` follows the Rule of Zero for its special member functions.

### Image input and output

`src/image_io.cpp` provides two ways to read and write images.

| Source or destination | Decode | Encode |
|---|---|---|
| File | `load_image(path)` | `save_png(image, path)` |
| Memory | `decode_image(bytes)` | `encode_png(image)` |

Before decoding an upload, `decode_image()` reads the dimensions and checks
the pixel count. A small JPEG can expand into a large RGB buffer. At the
16-megapixel limit, the pixels alone take 48 million bytes in RGB8.
The file loader skips this upload-specific check.

Both decoders wrap the buffer returned by stb in a `std::unique_ptr` with
`stbi_image_free` as its deleter. `make_image()` checks the channel count
and dimensions, copies the pixels into a vector, then moves it into the
`Image`. Both paths reject images with alpha channels.

Both PNG writers use `checked_png_layout()` to check the row size and
dimensions against the encoder's integer limits. For in-memory output,
stb calls `write_png_bytes()` to append the encoded bytes to a string.
If the append fails, the callback records the exception so stb can free
its temporary buffer before `encode_png()` rethrows it.

### Filters and edge sampling

The simple operations live in `src/operations.cpp`, while Gaussian blur
has its own implementation in `src/gaussian_blur.cpp`.

Box blur, Gaussian blur, and Sobel share the internal
`src/pixel_sampling.hpp` helper. It converts a pixel coordinate plus a
signed offset to a valid, clamped index. For example, sampling one pixel
to the left of column zero selects column zero. This gives all three
filters the same edge replication rule and avoids unsigned wraparound.

Box blur averages nine samples. Sobel applies two gradient kernels and
combines them into a rounded magnitude. Gaussian blur builds a normalized
one-dimensional kernel, applies it horizontally, then applies it vertically.
The horizontal buffer retains floating-point values until the second pass
finishes, avoiding intermediate rounding. Each output image receives its own
pixel vector by moving the vector into the result.

### Pipeline and command-line application

The CLI processes this command in five steps.

```text
media_demo input.jpg edges.png --grayscale --gaussian-blur 3 1.0 --sobel
```

1. `src/main.cpp` validates the invocation and loads the input image.
2. `cli::parse_operations()` in `src/cli.cpp` converts the argument views
   into a `std::vector<image::Operation>` containing `image::GrayscaleOperation{}`,
   `image::GaussianBlurOperation{3, 1.0}`, and `image::SobelOperation{}`.
3. `apply_pipeline()` in `src/pipeline.cpp` copies the input image once
   to preserve the caller's image. It visits each operation in order.
4. The visitor's overload for each operation calls the matching filter.
   Thresholding mutates the current image, while the other operations
   return a new image that replaces it.
5. `main()` saves the completed result as PNG and reports success.

The CLI only needs to understand paths, arguments, and diagnostics.
The media core receives typed operations and works directly with images.
When parsing fails or an operation throws, execution exits before saving
any intermediate result.

### Adding an image operation

To add another grayscale filter, start in the shared library.

1. Declare the function in `include/media/operations.hpp` and implement it
   in the media core. Validate the input and enforce Gray8 if required.
2. Add an operation type to `include/media/pipeline.hpp`, including any
   parameters, and add it to the `image::Operation` variant.
3. Add an overload to the visitor in `src/pipeline.cpp`. The compiler
   requires the visitor to support every alternative in the variant.
4. If CLI access is needed, parse the new flag in `src/cli.cpp` and
   update its usage text.
5. Check expected pixel values in `tests/media_tests.cpp` and any new CLI
   behavior in `tests/media_cli.py`. To expose the operation over HTTP,
   register a handler in `server/app/routes/image.cpp` and pass its operations
   to `process_image()`.

## Testing

`tests/media_tests.cpp` checks filters against small images with known pixel
values. It also compares the file and memory decoders using the sample JPEG
and checks that PNG encoding preserves the processed pixels.

`tests/http_loopback.py` starts `media_server` and sends requests over a local
connection. For the grayscale route, it uploads a red pixel and checks that
the response contains a grayscale PNG with a pixel value of 76. It repeats
the request with a gray pixel of the same value and checks error responses
for missing, invalid, and oversized images.

See [Run the tests](../README.md#run-the-tests) for CTest commands and
[Test the grayscale endpoint](../README.md#test-the-grayscale-endpoint)
for a manual comparison with the CLI.
