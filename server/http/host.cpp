#include "http/host.hpp"
#include "http/error.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#endif

#include <algorithm>
#include <charconv>
#include <string>

namespace {
    void validate_hostname(std::string_view hostname) {
        // Allow one optional trailing dot
        if (!hostname.empty() && hostname.back() == '.') {
            hostname.remove_suffix(1);
        }

        if (hostname.empty() || hostname.size() > 253) {
            throw http_errors::bad_request("Invalid hostname length");
        }

        const auto is_alphanumeric = [](unsigned char c) {
            return (c >= 'A' && c <= 'Z')
                || (c >= 'a' && c <= 'z')
                || (c >= '0' && c <= '9');
        };

        std::size_t start{0};

        while (start < hostname.size()) {
            const auto dot = hostname.find('.', start);
            const auto end = dot ==  std::string_view::npos
                ? hostname.size()
                : dot;

            const auto label = hostname.substr(start, end - start);

            if (label.empty() || label.size() > 63) {
                throw http_errors::bad_request("Invalid hostname label length");
            }

            if (!is_alphanumeric(label.front())
            || !is_alphanumeric(label.back())) {
                throw http_errors::bad_request(
                    "Hostname must start and end with a letter or digit"
                );
            }

            if (!std::all_of(
                label.begin(), label.end(),
                [&](unsigned char c) {
                    return is_alphanumeric(c) || c == '-';
                })) {
                throw http_errors::bad_request("Invalid hostname chracter");
            }

            if (dot == std::string_view::npos) {
                break;
            }

            start = dot + 1;

            // Reject empty final label after removing
            // one trailing dot (if another dot exists)
            if (start == hostname.size()) {
                throw http_errors::bad_request("Empty hostname label");
            }
        }
    }

    bool is_valid_ipv4(std::string_view addr_text) {
        // InetPtonA requires null-terminated string--convert to std::string
        const std::string address{addr_text};

#ifdef _WIN32
        IN_ADDR parsed{};

        return InetPtonA(
            AF_INET,
            address.c_str(),
            &parsed
        ) == 1;
#else
        in_addr parsed{};

        return inet_pton(
            AF_INET,
            address.c_str(),
            &parsed
        ) == 1;
#endif
    }

    bool is_valid_ipv6(std::string_view addr_text) {

        // InetPtonA requires null-terminated string--convert to std::string
        const std::string address{addr_text};

#ifdef _WIN32
        IN6_ADDR parsed{};

        return InetPtonA(
            AF_INET6,
            address.c_str(),
            &parsed
        ) == 1;
#else
        in6_addr parsed{};

        return inet_pton(
            AF_INET6,
            address.c_str(),
            &parsed
        ) == 1;
#endif
    }

    void validate_port(std::string_view value) {
        if (std::any_of(
            value.begin(),
            value.end(),
            [](unsigned char c) {
                return (c < '0' || c > '9');
            }
        )) {
            throw http_errors::bad_request("Address port must be a valid port number");
        }

        int port{};
        auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), port);

        // Ensure all characters were consumed in conversion (e.g. ptr at end of string)
        if (ec != std::errc() || ptr != value.data() + value.size()) {
            throw http_errors::bad_request("Port number must be a valid number");
        }

        // Valid ports are 0 - 65535
        if (port < 0 || port > 65535) {
            throw http_errors::bad_request("Port number must be in the range 0 - 65535");
        }

    }
}

void validate_host(std::string_view host_authority) {
    if (host_authority.empty()) {
        throw http_errors::bad_request("Host value cannot be empty.");
    }

    if (host_authority.front() == '[') {
        const auto closing_bracket = host_authority.find(']');
        if (closing_bracket == std::string_view::npos) {
            throw http_errors::bad_request("Missing closing IPv6 bracket");
        }

        const auto address = host_authority.substr(1, closing_bracket - 1);
        if (!is_valid_ipv6(address)) {
            throw http_errors::bad_request("IPv6 address as hostname is malformed");
        }

        const auto port_separator = closing_bracket + 1;
        if (port_separator == host_authority.size()) {
            return;
        }
        if (host_authority[port_separator] != ':') {
            throw http_errors::bad_request("Missing colon delimiter between hostname and port");
        }
        validate_port(host_authority.substr(port_separator + 1));
        return;
    }

    const auto delimiter = host_authority.find(':');
    const auto host = host_authority.substr(0, delimiter);

    // A dotted numeric host must be a valid IPv4 address.
    const bool is_ipv4 = host.find('.') != std::string_view::npos
        && std::all_of(host.begin(), host.end(), [](unsigned char c) {
            return (c >= '0' && c <= '9') || c == '.';
        });

    if (is_ipv4) {
        if (!is_valid_ipv4(host)) {
            throw http_errors::bad_request("IPv4 address as hostname is malformed");
        }
    } else {
        validate_hostname(host);
    }

    if (delimiter != std::string_view::npos) {
        validate_port(host_authority.substr(delimiter + 1));
    }
}
