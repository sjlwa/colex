#pragma once

#include "colex/core/types.hpp"

#include <opencv2/core.hpp>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace colex::utils {

class ImageError : public std::runtime_error {
public:
    explicit ImageError(const std::string& message) : std::runtime_error(message) {}
};

void validate_image(const cv::Mat& image, std::string_view context = "image");
[[nodiscard]] bool is_valid_image(const cv::Mat& image) noexcept;

[[nodiscard]] ImageDimensions dimensions_of(const cv::Mat& image) noexcept;

cv::Mat normalize_image(const cv::Mat& image);
[[nodiscard]] cv::Mat load_image(const std::filesystem::path& path);
void save_image(const std::filesystem::path& path, const cv::Mat& image);

[[nodiscard]] cv::Mat to_grayscale(const cv::Mat& image);
[[nodiscard]] cv::Mat gaussian_blur(const cv::Mat& image, int kernel_size = 3);

}  // namespace colex::utils
