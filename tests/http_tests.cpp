#include "http/error.hpp"
#include "http/header.hpp"
#include "http/request.hpp"
#include "http/request_line.hpp"
#include "http/response.hpp"
#include "http/router.hpp"
#include "http/request_headers.hpp"

#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
    // Keep checks active in Release builds, where assert may be disabled.
    void require(bool condition, std::string_view message) {
        if (!condition) {
            throw std::runtime_error{std::string{message}};
        }
    }

    template <typename Exception, typename Function>
    Exception expect_exception(Function action, std::string_view message) {
        try {
            action();
        } catch (const Exception& error) {
            return error;
        }

        throw std::runtime_error{std::string{message}};
    }

    void test_request_line() {
        const auto line = parse_request_line("GET /images?filter=sobel HTTP/1.1");
        require(line.method == "GET", "Request method was not parsed");
        require(line.target == "/images?filter=sobel", "Request target was not preserved");
        require(line.version == "HTTP/1.1", "Request version was not parsed");

        for (const auto input : {
            "GET  / HTTP/1.1", "G@T / HTTP/1.1", "GET images HTTP/1.1",
            "GET /#fragment HTTP/1.1", "GET / HTTP/1.0"
        }) {
            const auto error = expect_exception<HTTPError>(
                [&] { parse_request_line(input); }, input
            );
            require(error.status_code == 400, input);
        }

        const std::string target = "/" + std::string(4080, 'a');
        const std::string boundary = "GET " + target + " HTTP/1.1";
        require(boundary.size() == 4094, "Incorrect request-line test fixture");
        require(parse_request_line(boundary).target == target, "Maximum request line rejected");

        const auto error = expect_exception<HTTPError>(
            [&] { parse_request_line(boundary + 'x'); }, "Oversized request line accepted"
        );
        require(error.status_code == 414, "Oversized request line must return 414");
    }

    void test_headers() {
        const auto header = parse_header_line("X-Custom: \t value:detail \t");
        require(header.name == "X-Custom", "Header name was not preserved");
        require(header.value == "value:detail", "Header value was not trimmed correctly");

        for (const auto input : {"NoColon", ": value", "Bad Name: value", "Host : x", "X: a\rb"}) {
            const auto error = expect_exception<HTTPError>(
                [&] { parse_header_line(input); }, input
            );
            require(error.status_code == 400, input);
        }

        for (const auto host : {"localhost", "example.org:8080", "127.0.0.1", "[::1]:80"}) {
            const auto framing = validate_request_headers({{"hOsT", host}});
            require(!framing.content_length.has_value(), "Missing Content-Length must be optional");
        }

        for (const auto host : {"", "-example.org", "a..b", "127.0.0.999", "[::1", "localhost:65536"}) {
            const auto error = expect_exception<HTTPError>(
                [&] { validate_request_headers({{"Host", host}}); }, host
            );
            require(error.status_code == 400, host);
        }

        struct InvalidFraming {
            std::vector<Header> headers;
            int status;
            std::string_view description;
        };

        const std::vector<InvalidFraming> invalid_cases{
            {{}, 400, "Missing Host"},
            {{{"Host", "a"}, {"host", "b"}}, 400, "Duplicate Host"},
            {{{"Host", "a"}, {"Content-Length", "1"}, {"content-length", "1"}}, 400, "Duplicate length"},
            {{{"Host", "a"}, {"Content-Length", "-1"}}, 400, "Signed length"},
            {{{"Host", "a"}, {"Content-Length", "1x"}}, 400, "Invalid length"},
            {{{"Host", "a"}, {"Content-Length", "12582913"}}, 413, "Oversized body"},
            {{{"Host", "a"}, {"Transfer-Encoding", "chunked"}}, 501, "Unsupported transfer encoding"},
            {{{"Host", "a"}, {"Content-Length", "1"}, {"Transfer-Encoding", "chunked"}}, 400, "Conflicting framing"},
            {{{"Host", "a"}, {"Expect", "100-continue"}}, 417, "Unsupported expectation"}
        };

        for (const auto& test : invalid_cases) {
            const auto error = expect_exception<HTTPError>(
                [&] { validate_request_headers(test.headers); }, test.description
            );
            require(error.status_code == test.status, test.description);
        }

        const auto framing = validate_request_headers({
            {"Host", "localhost"}, {"cOnTeNt-LeNgTh", "12582912"},
            {"X-Note", "first"}, {"X-Note", "second"}
        });
        require(framing.content_length == 12 * 1024 * 1024, "Maximum body size rejected");
    }

    void test_complete_request() {
        const std::string body{"a\0b\r\n", 5};
        const std::string bytes = "POST /images HTTP/1.1\r\nHost: localhost\r\n"
                                  "Content-Length: 5\r\n\r\n" + body + "extra";
        const auto head_end = find_request_head_end(bytes);
        require(head_end.has_value(), "Complete head not found");
        auto head = parse_request_head(std::string_view{bytes}.substr(0, *head_end));
        require(head.body_length == 5, "Incorrect expected body length");
        const auto request = complete_request(std::move(head), bytes.substr(*head_end));

        require(request.request_line.method == "POST", "Incorrect request method");
        require(request.request_line.target == "/images", "Incorrect request target");
        require(request.headers.size() == 2, "Incorrect request header count");
        require(request.body == body, "Body must preserve binary bytes and respect Content-Length");
    }

    void test_request_head_boundaries() {
        require(!find_request_head_end("GET / HTTP/1.1\r\nHost: localhost\r\n\r"),
                "Partial header terminator was accepted");

        const std::string line = "GET /" + std::string(4080, 'a') + " HTTP/1.1";
        require(!find_request_head_end(line + '\r'), "CR at request-line limit must remain incomplete");
        auto error = expect_exception<HTTPError>(
            [&] { find_request_head_end(line + 'x'); }, "Request-line overflow was accepted"
        );
        require(error.status_code == 414, "Wrong request-line overflow status");

        const std::string prefix = "GET / HTTP/1.1\r\nHost: localhost\r\nX-Padding: ";
        const std::string suffix = "\r\n\r\n";
        const auto padding = std::string(max_header_bytes - prefix.size() - suffix.size(), 'x');
        const auto maximum = prefix + padding + suffix;
        require(find_request_head_end(maximum) == max_header_bytes, "Maximum headers rejected");
        require(find_request_head_end(maximum + "body") == max_header_bytes,
                "Body incorrectly counted toward header limit");
        error = expect_exception<HTTPError>(
            [&] { find_request_head_end(prefix + padding + 'x' + suffix); }, "Header overflow accepted"
        );
        require(error.status_code == 431, "Wrong header overflow status");

        error = expect_exception<HTTPError>(
            [] { parse_request_head("PUT / HTTP/1.1\r\nHost: localhost\r\n\r\n"); },
            "Unsupported method accepted"
        );
        require(error.status_code == 501, "Wrong unsupported method status");

        auto head = parse_request_head("POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 2\r\n\r\n");
        error = expect_exception<HTTPError>(
            [&] { complete_request(head, "a"); }, "Short body accepted"
        );
        require(error.status_code == 400, "Wrong incomplete body status");
    }

    void test_router() {
        Router router;
        const Handler handler = [](const Request& request) {
            return Response{200, "OK", "text/plain", request.request_line.target};
        };
        router.register_handler("POST", "/images", handler);
        router.register_handler("GET", "/images", handler);
        router.register_handler("GET", "/error", [](const Request&) -> Response {
            throw http_errors::unprocessable_content("Invalid image");
        });
        router.register_handler("GET", "/failure", [](const Request&) -> Response {
            throw std::runtime_error{"Internal failure"};
        });

        const auto dispatch = [&](std::string_view line) {
            return router.dispatch(Request{parse_request_line(line), {}, std::nullopt});
        };

        router.register_handler("GET", "/count", [count = 0](const Request&) mutable {
            return Response{200, "OK", "text/plain", std::to_string(++count)};
        });
        require(dispatch("GET /count HTTP/1.1").body == "1", "First handler invocation failed");
        require(dispatch("GET /count HTTP/1.1").body == "2", "Stored handler state was lost");

        const auto response = dispatch("GET /images?filter=sobel HTTP/1.1");
        require(response.status_code == 200, "Query string prevented route matching");
        require(response.body == "/images?filter=sobel", "Handler did not receive original target");
        require(dispatch("GET /missing HTTP/1.1").status_code == 404, "Unknown path must return 404");

        const auto disallowed = dispatch("PUT /images HTTP/1.1");
        require(disallowed.status_code == 405, "Disallowed method must return 405");
        require(disallowed.extra_headers == std::vector<std::string>{"Allow: POST, GET"},
                "Allow header must preserve registration order");
        require(dispatch("GET /failure HTTP/1.1").status_code == 500, "Handler failure must return 500");

        const auto error = expect_exception<HTTPError>(
            [&] { dispatch("GET /error HTTP/1.1"); }, "Handler HTTP error was swallowed"
        );
        require(error.status_code == 422, "Handler HTTP status was replaced");

        expect_exception<std::invalid_argument>(
            [&] { router.register_handler("GET", "/images", handler); }, "Duplicate route accepted"
        );
        expect_exception<std::invalid_argument>(
            [&] { router.register_handler("GET", "/images?x=1", handler); }, "Query in route accepted"
        );
        expect_exception<std::invalid_argument>(
            [&] { router.register_handler("G@T", "/", handler); }, "Invalid route method accepted"
        );
        expect_exception<std::invalid_argument>(
            [&] { router.register_handler("GET", "/", {}); }, "Empty handler accepted"
        );
    }

    void test_response() {
        const std::string body{"a\0b", 3};
        const Response response{200, "OK", "application/octet-stream", body, {"X-Test: yes"}};
        const std::string expected = "HTTP/1.1 200 OK\r\n"
                                     "Content-Type: application/octet-stream\r\n"
                                     "Content-Length: 3\r\n"
                                     "Connection: close\r\n"
                                     "X-Test: yes\r\n\r\n" + body;
        require(serialize_response(response) == expected, "Response framing or binary body changed");

        const std::vector<Response> invalid_responses{
            {99, "Invalid", "text/plain", ""},
            {200, "OK\r\nInjected", "text/plain", ""},
            {200, "OK", "", ""},
            {200, "OK", "text/plain", "", {"content-LENGTH: 5"}},
            {200, "OK", "text/plain", "", {"X-Test: a\r\nb"}}
        };

        for (const auto& invalid : invalid_responses) {
            expect_exception<std::invalid_argument>(
                [&] { serialize_response(invalid); }, "Invalid response accepted"
            );
        }
    }
}

int main() {
    try {
        test_request_line();
        test_headers();
        test_complete_request();
        test_request_head_boundaries();
        test_router();
        test_response();
        std::cout << "HTTP regression tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "HTTP regression test failed: " << error.what() << '\n';
        return 1;
    }
}
