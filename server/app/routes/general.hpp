#pragma once

// Contains general route handlers such as '/' and '/health'
// (may contain more routes in the future)

class Router;

namespace routes {
    void register_general_routes(Router& router);
}