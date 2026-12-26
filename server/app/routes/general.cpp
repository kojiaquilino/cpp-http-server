#include "app/routes/general.hpp"
#include "http/router.hpp"

namespace {
    Response home(const Request&) {
        return Response{200, "OK", "text/plain", "Hello :)"};
    }

    Response health_check(const Request&) {
        return Response{200, "OK", "text/plain", "OK"};
    }
}

namespace routes {
    void register_general_routes(Router& router) {
        router.register_handler("GET", "/", home);
        router.register_handler("GET", "/health", health_check);
    }
}