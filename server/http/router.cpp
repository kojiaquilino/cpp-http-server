#include "http/error.hpp"
#include "http/request.hpp"
#include "http/request_line.hpp"
#include "http/router.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

void Router::register_handler(std::string method, std::string path, Handler handler) {

    // Check for invalid method string
    if(method.empty()) {
        throw std::invalid_argument("Method cannot be empty.");
    } else if(request_line::has_invalid_method_character(method)) {
        throw std::invalid_argument("Method contains invalid characters.");
    }

    // Check for invalid path string
    if(path.empty()) {
        throw std::invalid_argument("Path cannot be empty.");
    } else if(request_line::has_invalid_target_character(path) || path.find('?') != std::string::npos) {
        throw std::invalid_argument("Path contains invalid characters.");
    }

    // Check for prefixed '/' in path
    if(path.front() != '/') {
        throw std::invalid_argument("Requested path must start with '/'.");
    }

    // Check for invalid/empty handler function
    if(!handler) {
        throw std::invalid_argument{"Route handler cannot be empty."};
    }

    auto path_routes = routes_.find(path);
    if (path_routes == routes_.end()) {
        std::vector<Route> routes;
        routes.push_back(Route{std::move(method), std::move(handler)});
        routes_.emplace(std::move(path), std::move(routes));
        return;
    }

    auto& routes = path_routes->second;
    const auto duplicate = std::find_if(routes.begin(), routes.end(), [&](const Route& route) {
        return route.method == method;
    });
    if (duplicate != routes.end()) {
        throw std::invalid_argument{"Route is already registered."};
    }

    routes.push_back(Route{std::move(method), std::move(handler)});
}

Response Router::dispatch(const Request& request) const {
    const auto& method = request.request_line.method;
    const auto& target = request.request_line.target;
    const auto path = target.substr(0, target.find('?'));

    const auto path_routes = routes_.find(path);
    if (path_routes == routes_.end()) {
        return Response{http_errors::not_found("Path does not exist.")};
    }

    const auto& routes = path_routes->second;
    const auto route = std::find_if(routes.begin(), routes.end(), [&](const Route& entry) {
        return entry.method == method;
    });
    if (route == routes.end()) {
        std::vector<std::string> allowed;
        allowed.reserve(routes.size());
        for (const auto& entry : routes) {
            allowed.push_back(entry.method);
        }
        return Response{http_errors::method_not_allowed("The requested method is not allowed for this path."), allowed};
    }

    try {
        return route->handler(request);
    } catch (const HTTPError&) {
        throw;
    } catch (const std::exception&) {
        return Response{http_errors::internal_server_error("An error occurred when processing the request.")};
    }
}
