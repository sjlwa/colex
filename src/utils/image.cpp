#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <string_view>

namespace colex::utils {
namespace {

[[nodiscard]] const char* depth_name(int depth) {
    switch (depth) {
        case CV_8U:
            return "8-bit unsigned";
        case CV_16U:
            return "16-bit unsigned";
        case CV_32F:
            return "32-bit float";
        default:
            return "unsupported";
    }
}

}  // namespace

void validate_image(const cv::Mat& image, std::string_view context) {
    if (image.empty() || image.rows <= 0 || image.cols <= 0) {
        throw ImageError(fmt::format("{} is empty", context));
    }
    if (image.dims != 2) {
        throw ImageError(fmt::format("{} must be two-dimensional", context));
    }
    const int channels = image.channels();
    if (channels != 1 && channels != 3 && channels != 4) {
        throw ImageError(
            fmt::format("{} has unsupported channel count: {}", context, channels));
    }
    const int depth = image.depth();
    if (depth != CV_8U && depth != CV_16U && depth != CV_32F) {
        throw ImageError(fmt::format("{} has unsupported depth: {}", context, depth_name(depth)));
    }
}

bool is_valid_image(const cv::Mat& image) noexcept {
    try {
        validate_image(image);
        return true;
    } catch (const ImageError&) {
        return false;
    }
}

ImageDimensions dimensions_of(const cv::Mat& image) noexcept {
    return {image.cols, image.rows};
}

cv::Mat normalize_image(const cv::Mat& image) {
    validate_image(image);

    cv::Mat eight_bit;
    if (image.depth() == CV_8U) {
        eight_bit = image;
    } else {
        const double scale = image.depth() == CV_16U ? 255.0 / 65535.0 : 255.0;
        image.convertTo(eight_bit, CV_8U, scale);
    }

    if (eight_bit.channels() == 3) {
        return eight_bit.clone();
    }

    cv::Mat bgr;
    if (eight_bit.channels() == 1) {
        cv::cvtColor(eight_bit, bgr, cv::COLOR_GRAY2BGR);
    } else {
        cv::cvtColor(eight_bit, bgr, cv::COLOR_BGRA2BGR);
    }
    return bgr;
}

cv::Mat load_image(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        throw ImageError(fmt::format("image file does not exist: {}", path.string()));
    }
    if (!std::filesystem::is_regular_file(path)) {
        throw ImageError(fmt::format("image path is not a regular file: {}", path.string()));
    }

    const cv::Mat raw = cv::imread(path.string(), cv::IMREAD_UNCHANGED);
    if (raw.empty()) {
        throw ImageError(fmt::format("failed to decode image: {}", path.string()));
    }
    return normalize_image(raw);
}

void save_image(const std::filesystem::path& path, const cv::Mat& image) {
    validate_image(image);

    if (path.has_parent_path()) {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            throw ImageError(fmt::format("failed to create output directory '{}': {}",
                                         path.parent_path().string(),
                                         error.message()));
        }
    }

    if (!cv::imwrite(path.string(), image)) {
        throw ImageError(fmt::format("failed to write image: {}", path.string()));
    }
}

cv::Mat to_grayscale(const cv::Mat& image) {
    validate_image(image);

    if (image.channels() == 1) {
        return image.clone();
    }

    cv::Mat gray;
    const int conversion = image.channels() == 4 ? cv::COLOR_BGRA2GRAY : cv::COLOR_BGR2GRAY;
    cv::cvtColor(image, gray, conversion);
    return gray;
}

cv::Mat gaussian_blur(const cv::Mat& image, int kernel_size) {
    validate_image(image);
    if (kernel_size < 1 || kernel_size % 2 == 0) {
        throw ImageError(
            fmt::format("blur kernel size must be a positive odd number, got {}", kernel_size));
    }

    cv::Mat blurred;
    cv::GaussianBlur(image, blurred, cv::Size(kernel_size, kernel_size), 0.0);
    return blurred;
}

}  // namespace colex::utils
