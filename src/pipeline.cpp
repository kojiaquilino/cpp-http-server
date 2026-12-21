#include "media/pipeline.hpp"
#include "media/operations.hpp"

#include <variant>

namespace {
    // One overload per operation type. Adding a new variant alternative
    // requires an overload before std::visit can compile.
    struct ApplyOperation {
        Image& image;

        void operator()(GrayscaleOperation) const {
            image = to_grayscale(image);
        }

        void operator()(ThresholdOperation operation) const {
            threshold(image, operation.cutoff);
        }

        void operator()(BoxBlurOperation) const {
            image = box_blur(image);
        }

        void operator()(GaussianBlurOperation operation) const {
            image = gaussian_blur(image, operation.radius, operation.sigma);
        }

        void operator()(SobelOperation) const {
            image = sobel(image);
        }
    };
}

Image apply_pipeline(const Image& image, const std::vector<PipelineOperation>& operations) {
    image.validate();
    Image output = image;

    for (const auto& operation : operations) {
        std::visit(ApplyOperation{output}, operation);
    }

    return output;
}
