#pragma once

#include "http/request.hpp"
#include "http/response.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

using Handler = std::function<Response(const Request&)>;

class Router {
public:
    /// Registers a handler for a unique method and path.
    void register_handler(std::string method, std::string path, Handler handler);

    /// Dispatches by method and path, ignoring the query string for matching.
    Response dispatch(const Request& request) const;

private:
    struct Route {
        std::string method;
        Handler handler;
    };

    // Each path owns its handlers in registration order for the Allow header.
    std::unordered_map<std::string, std::vector<Route>> routes_;
};
