# Project architecture

## Server

The server uses blocking TCP sockets and processes one request per connection.

```text
media_server (main)
        |
server_application (handle_connection)
        |
        +---- server_net (socket ownership and byte transfers)
        |
        +---- server_http (request parsing, routing and serialization)
```

CMake builds the transport and HTTP libraries independently.
The application library connects them. HTTP unit tests can link against
`server_http` alone and exercise parsing from memory.
Host address validation uses OS address conversion functions,
so Windows links both libraries with `Ws2_32`.

### Networking

- `server/net/platform.hpp` defines native socket handles and interprets
  Windows and POSIX socket errors.
- `server/net/socket.hpp` defines the move-only owner of a socket handle.
  Moving transfers ownership, and destruction releases the handle.
- `server/net/network.hpp` declares listener operations, bounded reads,
  complete writes and transport errors.

Before each socket operation, networking calculates the time remaining
until its deadline and configures the OS timeout. Interrupted calls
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

Register the handler in `server/main.cpp` before starting the accept loop.

```cpp
router.register_handler("GET", "/health", [](const Request&) {
    return Response{200, "OK", "text/plain", "Healthy"};
});
```

Each path has an ordered collection of method-handler entries. An unknown
path returns 404. A path that exists with a different supported method
returns 405 with an Allow header in registration order. An unsupported
request method is rejected during parsing.

The application calls the registered handler directly, so a callable
that owns state retains that state across requests. The current server
dispatches sequentially. Future concurrent request handling will need
to consider the synchronization requirements of stateful handlers.

## Image processing library

The media library has three CMake targets:

```text
media_demo (command-line application)
        |
media_io (load_image and save_png)
        |
media_core (Image, filters and pipeline)
```

The media library is independent of the HTTP server. A future image-processing
route can call the same library as the command-line application.

### Representation and ownership

An `Image` owns its pixels through a `std::vector<std::uint8_t>`. The
format determines the number of bytes per pixel. Gray8 uses one byte and
RGB8 uses three. Rows are stored contiguously, so a Gray8 pixel at `(x, y)`
has index `y * width + x`.

The helpers in `src/image_layout.hpp` and `src/image.cpp` check the
format, dimensions, and byte-count arithmetic. Both image validation and
file decoding use the same calculations. Public operations validate their
input because callers can modify an Image's public fields.

An image constructed from an existing vector copies its contents.
Passing an rvalue vector transfers the allocation:

```cpp
std::vector<std::uint8_t> pixels{0, 128, 255};
Image image{3, 1, PixelFormat::Gray8, std::move(pixels)};
```

The vector's own copy, move and destruction behavior manages the memory.
`Image` follows the Rule of Zero for its special member functions.

The stb decoder returns a separate allocation. `load_image()` wraps
that allocation in a `std::unique_ptr` with the appropriate stb deleter,
copies its bytes into a vector once, and moves the vector into the Image.
`save_png()` checks image dimensions and the encoder's integer scanline
limits before handing the pixels to stb.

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

For the invocation:

```text
media_demo input.jpg edges.png --grayscale --gaussian-blur 3 1.0 --sobel
```

1. `src/main.cpp` validates the invocation and loads the input image.
2. `cli::parse_operations()` in `src/cli.cpp` converts the argument views
   into a vector containing `GrayscaleOperation{}`,
   `GaussianBlurOperation{3, 1.0}`, and `SobelOperation{}`.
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

For another grayscale-only filter, use this sequence:

1. Declare the function in `include/media/operations.hpp` and implement it
   in the media core. Validate the input and enforce Gray8 if required.
2. Add an operation type to `include/media/pipeline.hpp`, including any
   parameters, and add it to `PipelineOperation`.
3. Add an overload to the visitor in `src/pipeline.cpp`. The compiler
   requires the visitor to support every alternative in the variant.
4. If CLI access is needed, parse the new flag in `src/cli.cpp` and
   update its usage text.
5. Add deterministic pixel tests and a CLI test for the new operation.

### Testing and coding conventions

CTest runs deterministic media tests, HTTP tests from memory, and local TCP
integration tests. The Python executable tests exercise the actual command
line and server behavior. Build and run the suite in Debug and Release.

Use descriptive names, focused functions, RAII, and standard containers.
Document public contracts in headers and explain details such as ownership,
edge sampling, deadline handling, and rounding where the implementation
needs them. Keep validation and error handling at the boundaries where the
relevant component can enforce its contract.
