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
