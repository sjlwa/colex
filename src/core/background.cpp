#include "colex/core/background.hpp"

#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace colex {
namespace {

int median_channel(std::vector<uchar>& values) {
    const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

cv::Mat to_bgra_8u(const cv::Mat& image) {
    cv::Mat eight_bit;
    if (image.depth() == CV_8U) {
        eight_bit = image;
    } else {
        const double scale = image.depth() == CV_16U ? 255.0 / 65535.0 : 255.0;
        image.convertTo(eight_bit, CV_MAKETYPE(CV_8U, image.channels()), scale);
    }

    cv::Mat bgra;
    if (eight_bit.channels() == 4) {
        bgra = eight_bit.clone();
    } else if (eight_bit.channels() == 3) {
        cv::cvtColor(eight_bit, bgra, cv::COLOR_BGR2BGRA);
    } else {
        cv::cvtColor(eight_bit, bgra, cv::COLOR_GRAY2BGRA);
    }
    return bgra;
}

}  // namespace

cv::Mat remove_background(const cv::Mat& image, const BackgroundRemovalOptions& options) {
    utils::validate_image(image, "background removal input");
    if (options.tolerance < 0 || options.tolerance > 255) {
        throw std::invalid_argument(
            fmt::format("background tolerance must be between 0 and 255, got {}",
                        options.tolerance));
    }

    cv::Mat bgra = to_bgra_8u(image);
    const int rows = bgra.rows;
    const int columns = bgra.cols;

    std::vector<uchar> blue;
    std::vector<uchar> green;
    std::vector<uchar> red;
    const std::size_t border_capacity =
        static_cast<std::size_t>(2 * (rows + columns));
    blue.reserve(border_capacity);
    green.reserve(border_capacity);
    red.reserve(border_capacity);

    const auto add_border_pixel = [&](int y, int x) {
        const cv::Vec4b& pixel = bgra.at<cv::Vec4b>(y, x);
        if (pixel[3] == 0) {
            return;
        }
        blue.push_back(pixel[0]);
        green.push_back(pixel[1]);
        red.push_back(pixel[2]);
    };

    for (int x = 0; x < columns; ++x) {
        add_border_pixel(0, x);
        if (rows > 1) {
            add_border_pixel(rows - 1, x);
        }
    }
    for (int y = 1; y + 1 < rows; ++y) {
        add_border_pixel(y, 0);
        if (columns > 1) {
            add_border_pixel(y, columns - 1);
        }
    }

    if (blue.empty()) {
        return bgra;
    }

    const int background_blue = median_channel(blue);
    const int background_green = median_channel(green);
    const int background_red = median_channel(red);
    const int tolerance = options.tolerance;
    const cv::Scalar lower(std::max(0, background_blue - tolerance),
                           std::max(0, background_green - tolerance),
                           std::max(0, background_red - tolerance));
    const cv::Scalar upper(std::min(255, background_blue + tolerance),
                           std::min(255, background_green + tolerance),
                           std::min(255, background_red + tolerance));

    cv::Mat bgr;
    cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
    cv::Mat candidates;
    cv::inRange(bgr, lower, upper, candidates);
    if (cv::countNonZero(candidates) == 0) {
        return bgra;
    }

    cv::Mat labels;
    cv::Mat statistics;
    cv::Mat centroids;
    const int component_count = cv::connectedComponentsWithStats(
        candidates, labels, statistics, centroids, 8, CV_32S);

    std::vector<bool> remove(static_cast<std::size_t>(component_count), false);
    bool any_removed = false;
    for (int label = 1; label < component_count; ++label) {
        const int left = statistics.at<int>(label, cv::CC_STAT_LEFT);
        const int top = statistics.at<int>(label, cv::CC_STAT_TOP);
        const int width = statistics.at<int>(label, cv::CC_STAT_WIDTH);
        const int height = statistics.at<int>(label, cv::CC_STAT_HEIGHT);
        if (left <= 0 || top <= 0 || left + width >= columns || top + height >= rows) {
            remove[static_cast<std::size_t>(label)] = true;
            any_removed = true;
        }
    }

    if (!any_removed) {
        return bgra;
    }

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const int label = labels.at<int>(y, x);
            if (label > 0 && remove[static_cast<std::size_t>(label)]) {
                bgra.at<cv::Vec4b>(y, x)[3] = 0;
            }
        }
    }

    if (options.feather) {
        std::vector<cv::Mat> channels;
        cv::split(bgra, channels);
        cv::GaussianBlur(channels[3], channels[3], cv::Size(3, 3), 0.0);
        cv::merge(channels, bgra);
    }

    return bgra;
}

}  // namespace colex
