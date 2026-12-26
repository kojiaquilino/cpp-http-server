#include "app/routes/image.hpp"
#include "http/router.hpp"
#include "image_io.hpp"
#include "pipeline.hpp"

namespace {
    // Processes image operation pipelines
    Response process_image(
        const Request& request,
        const std::vector<image::Operation>& operations
    ) {
        if (!request.body || request.body->empty()) {
            throw http_errors::bad_request("Request body must contain an image.");
        }

        const Image input = decode_image(*request.body);
        const Image output = apply_pipeline(input, operations);

        return Response{200, "OK", "image/png", encode_png(output)};
    }


    // will eventually remove, and just have a process_image handler
    Response grayscale(const Request& request) {
        const std::vector<image::Operation> operations{
            image::GrayscaleOperation{}
        };

        return process_image(request, operations);
    }
}

namespace routes {

    void register_image_routes(Router& router) {
        router.register_handler("POST", "/api/images/grayscale", grayscale);
    }

    // register image op handler here later
}