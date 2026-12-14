#include "colex/core/detector.hpp"

#include "colex/utils/image.hpp"
#include "grid_utils.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace colex {

std::string_view LineGridDetector::name() const noexcept {
    return "line";
}

DetectionResult LineGridDetector::detect(const cv::Mat& image,
                                         const DetectionOptions& options) const {
    const cv::Mat bgr = utils::normalize_image(image);
    const ImageDimensions image_size = utils::dimensions_of(bgr);
    const CellRect content = detail::content_bounds(bgr);
    if (content.empty()) {
        return detail::finalize_detection({}, image_size, std::string(name()), options);
    }

    const cv::Mat roi =
        bgr(cv::Rect(content.x, content.y, content.width, content.height));
    const cv::Mat gray = utils::to_grayscale(roi);

    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred, cv::Size(3, 3), 0.0);

    cv::Mat edges;
    cv::Canny(blurred, edges, 50.0, 150.0);

    const int horizontal_length = std::max(8, roi.cols / 40);
    const int vertical_length = std::max(8, roi.rows / 40);
    const int merge_gap = 2;

    cv::Mat horizontal;
    cv::morphologyEx(edges, horizontal, cv::MORPH_CLOSE,
                     cv::getStructuringElement(cv::MORPH_RECT,
                                               cv::Size(horizontal_length, 1)));
    cv::Mat vertical;
    cv::morphologyEx(edges, vertical, cv::MORPH_CLOSE,
                     cv::getStructuringElement(cv::MORPH_RECT,
                                               cv::Size(1, vertical_length)));

    const auto horizontal_bands =
        detail::projection_bands(horizontal, true, 0.5, merge_gap);
    const auto vertical_bands =
        detail::projection_bands(vertical, false, 0.5, merge_gap);

    std::vector<CellRect> cells = detail::cells_between_bands(
        vertical_bands, horizontal_bands, roi.cols, roi.rows, options.min_cell_size);
    for (auto& cell : cells) {
        cell.x += content.x;
        cell.y += content.y;
    }

    return detail::finalize_detection(std::move(cells), image_size, std::string(name()), options);
}

}  // namespace colex
