"""Exercise the media_server executable using real TCP connections."""

import socket
import subprocess
import sys
import tempfile
import time
import zlib

from media_cli import png_bytes


ADDRESS = ("127.0.0.1", 8080)
HELLO = (
    b"HTTP/1.1 200 OK\r\n"
    b"Content-Type: text/plain\r\n"
    b"Content-Length: 8\r\n"
    b"Connection: close\r\n\r\nHello :)"
)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def read_response(connection):
    chunks = []
    while True:
        chunk = connection.recv(65536)
        if not chunk:
            return b"".join(chunks)
        chunks.append(chunk)


def exchange(*fragments, incomplete=False):
    with socket.create_connection(ADDRESS, timeout=15) as connection:
        for index, fragment in enumerate(fragments):
            if index:
                # Give the server a chance to consume the previous fragment.
                time.sleep(0.05)
            connection.sendall(fragment)
        if incomplete:
            connection.shutdown(socket.SHUT_WR)
        return read_response(connection)


def check_response(response, status, description):
    head, separator, body = response.partition(b"\r\n\r\n")
    require(separator, f"{description}: missing header terminator")
    status_line, *lines = head.split(b"\r\n")
    require(status_line.startswith(f"HTTP/1.1 {status} ".encode()),
            f"{description}: received {status_line!r}")
    headers = dict(line.split(b": ", 1) for line in lines)
    require(headers.get(b"Content-Length") == str(len(body)).encode(),
            f"{description}: incorrect Content-Length")
    require(headers.get(b"Connection") == b"close",
            f"{description}: expected Connection: close")
    return headers


def wait_until_listening(server):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        require(server.poll() is None, "media_server exited before listening")
        try:
            with socket.create_connection(ADDRESS, timeout=0.2):
                return
        except ConnectionRefusedError:
            time.sleep(0.05)
    raise RuntimeError("media_server did not start listening")


def test_grayscale():
    def upload(body):
        return exchange(
            b"POST /api/images/grayscale HTTP/1.1\r\nHost: localhost\r\n"
            b"Content-Type: image/png\r\n"
            + f"Content-Length: {len(body)}\r\n\r\n".encode() + body
        )

    headers = check_response(exchange(b"GET /api/images/grayscale HTTP/1.1\r\nHost: localhost\r\n\r\n"),
                             405, "GET grayscale")
    require(headers.get(b"Allow") == b"POST", "Grayscale must advertise POST")
    check_response(upload(b""), 400, "Empty image")
    check_response(upload(b"invalid"), 422, "Corrupt image")
    check_response(upload(b"P5\n4001 4000\n255\n"), 413, "Image exceeds pixel limit")

    for color_type, pixel in [(2, bytes([255, 0, 0])), (0, bytes([76]))]:
        response = upload(png_bytes(1, 1, color_type, pixel))
        headers = check_response(response, 200, "Grayscale upload")
        require(headers.get(b"Content-Type") == b"image/png", "Expected PNG response")
        png = response.partition(b"\r\n\r\n")[2]
        require(png.startswith(b"\x89PNG\r\n\x1a\n"), "Invalid PNG signature")
        require(png[16:26] == bytes([0, 0, 0, 1, 0, 0, 0, 1, 8, 0]), "Expected 1x1 Gray8 PNG")
        # stb writes one IDAT chunk. Every PNG filter preserves the first pixel.
        data = png.index(b"IDAT") + 4
        length = int.from_bytes(png[data - 8:data - 4], "big")
        row = zlib.decompress(png[data:data + length])
        require(row[1:] == bytes([76]), "Unexpected grayscale value")


def run_cases():
    test_grayscale()
    require(exchange(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n") == HELLO,
            "GET / response changed")
    require(exchange(b"GET /?filter=gray HTTP/1.1\r\nHost: localhost\r\n\r\n") == HELLO,
            "Query string prevented routing")

    for request, status, description in (
        (b"GET /missing HTTP/1.1\r\nHost: localhost\r\n\r\n", 404, "Unknown path"),
        (b"GET / HTTP/1.1\r\n\r\n", 400, "Missing Host"),
        (b"PUT / HTTP/1.1\r\nHost: localhost\r\n\r\n", 501, "Unsupported method"),
        (b"GET / HTTP/1.1\r\nHost: localhost\r\nExpect: 100-continue\r\n\r\n",
         417, "Unsupported Expect"),
        (b"POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 12582913\r\n\r\n",
         413, "Oversized body"),
    ):
        check_response(exchange(request), status, description)

    fragmented = exchange(
        b"GET / HTTP/1.1\r", b"\nHo", b"st: localhost\r\n\r", b"\n"
    )
    require(fragmented == HELLO, "Fragmented request failed")

    response = exchange(
        b"POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\n\r\na",
        b"\0b", b"\r\n"
    )
    headers = check_response(response, 405, "Fragmented binary body")
    require(headers.get(b"Allow") == b"GET", "Missing Allow header")
    check_response(exchange(
        b"POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 12582912\r\n\r\n",
        b"x" * (12 * 1024 * 1024)
    ), 405, "Maximum request body")

    # Check both exact limits and early rejection with unread TCP data.
    line = b"GET /" + b"x" * 4080 + b" HTTP/1.1"
    check_response(exchange(line + b"\r", b"\nHost: localhost\r\n\r\n"),
                   404, "Maximum request line split across reads")
    check_response(exchange(line + b"x"),
                   414, "Oversized request line")
    check_response(exchange(line + b"x" + b"z" * 10000),
                   414, "Oversized request line with unread bytes")
    require(exchange(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n" + b"x" * 10000) == HELLO,
            "Trailing input interfered with response delivery")

    prefix = b"GET / HTTP/1.1\r\nHost: localhost\r\nX-Padding: "
    suffix = b"\r\n\r\n"
    padding = b"x" * (20 * 1024 - len(prefix) - len(suffix))
    require(exchange(prefix + padding + suffix) == HELLO, "Maximum header section rejected")
    check_response(exchange(prefix + padding + b"xxxx"), 431, "Header limit without terminator")

    check_response(exchange(b"GET / HTTP/1.1\r\nHost:", incomplete=True),
                   400, "Incomplete header")
    check_response(exchange(
        b"POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\n\r\na",
        incomplete=True
    ), 400, "Incomplete body")
    require(exchange(incomplete=True) == b"", "Empty connection received a response")

    # The client remains connected but stops sending, exercising the receive deadline.
    check_response(exchange(b"GET / HTTP/1.1\r\nHost:"), 408, "Header receive timeout")
    check_response(exchange(
        b"POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\n\r\na"
    ), 408, "Body receive timeout")
    # The body must use the time remaining from the header receive budget.
    with socket.create_connection(ADDRESS, timeout=12) as connection:
        started = time.monotonic()
        connection.sendall(b"POST / HTTP/1.1\r\nHost: localhost\r\n")
        time.sleep(6)
        connection.sendall(b"Content-Length: 3\r\n\r\na")
        check_response(read_response(connection), 408, "Shared header and body deadline")
        require(time.monotonic() - started < 14,
                "Body receive reset the request deadline")

    require(exchange(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n") == HELLO,
            "Server did not recover after rejected connections")


def main():
    # Avoid sending test requests to an already running server.
    try:
        with socket.create_connection(ADDRESS, timeout=0.2):
            raise RuntimeError("Port 8080 is already in use")
    except ConnectionRefusedError:
        pass

    # Store logs in a file so server output cannot fill a pipe and block it.
    with tempfile.TemporaryFile() as log:
        with subprocess.Popen([sys.argv[1]], stdout=log, stderr=log) as server:
            try:
                wait_until_listening(server)
                run_cases()
                require(server.poll() is None, "Server exited during tests")
                print("HTTP loopback tests passed.")
            except Exception:
                log.seek(0)
                print(log.read().decode(errors="replace"), file=sys.stderr)
                raise
            finally:
                if server.poll() is None:
                    server.terminate()
                    try:
                        server.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        server.kill()
                        server.wait()


if __name__ == "__main__":
    main()
