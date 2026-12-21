# Project architecture

## Networking

The server uses blocking TCP sockets. Each accepted connection has a single
owner and handles one HTTP request before closing.

- `server/net/platform.hpp` defines native socket handles and interprets
  Windows and POSIX socket errors.
- `server/net/socket.hpp` defines the move-only owner of a socket handle.
  Moving transfers ownership, and destruction releases the handle.
- `server/net/network.hpp` declares listener operations, bounded reads,
  complete writes and transport errors.
- `server/net/socket_io.cpp` coordinates HTTP request reception and response
  sending using these byte operations. The HTTP refactor will move this
  coordination into the server application layer.

### Receiving a request

The HTTP receiver creates a deadline using `std::chrono::steady_clock`.
It reads request headers through `net::receive_some`, then forwards the same
deadline when collecting the body. Before each read, networking calculates
the time left and configures the OS receive timeout.

For example, a client that sends headers over six seconds has about four
seconds remaining to finish the request body. Interrupted calls retry using
the original deadline. A zero-byte read indicates that the peer has closed
its sending end.

Networking throws `net::SocketError` for transport failures and
`net::SocketTimeout` for timeouts (including `net::DeadlineExceeded`).
HTTP request handling translates timeout errors into a 408 response.

### Sending a response

The response gets a separate ten-second send budget.
`net::send_all` sends bounded chunks and advances a non-owning view of the
remaining bytes after each successful write. It keeps the original
deadline until all bytes are sent.

The connection owner closes the socket when the request finishes or fails.
Closing a connection with unread data can produce a TCP reset. The HTTP
connection handling code will revisit early rejection and shutdown behavior.
