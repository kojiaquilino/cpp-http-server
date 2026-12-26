#include "app/routes/image.hpp"
#include "http/error.hpp"
#include "http/router.hpp"
#include "media/image_io.hpp"
#include "media/pipeline.hpp"

#include <stdexcept>
#include <vector>

namespace {
    Image decode_upload(const Request& request) {
        if (!request.body || request.body->empty()) {
            throw http_errors::bad_request("Request body must contain an image.");
        }

        try {
            return decode_image(*request.body);
        } catch (const std::length_error&) {
            throw http_errors::content_too_large("Image exceeds the pixel limit.");
        } catch (const std::runtime_error&) {
            throw http_errors::unprocessable_content("Unable to decode the uploaded image.");
        }
    }

    Response process_image(const Request& request, const std::vector<image::Operation>& operations) {
        const Image input = decode_upload(request);
        const Image output = apply_pipeline(input, operations);

        return Response{200, "OK", "image/png", encode_png(output)};
    }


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

}
