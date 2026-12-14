#include "colex/core/detector.hpp"

#include "colex/utils/image.hpp"
#include "grid_utils.hpp"

#include <opencv2/imgproc.hpp>

#include <string>
#include <utility>
#include <vector>

namespace colex {

std::string_view ProjectionGridDetector::name() const noexcept {
    return "projection";
}

DetectionResult ProjectionGridDetector::detect(const cv::Mat& image,
                                               const DetectionOptions& options) const {
    const cv::Mat bgr = utils::normalize_image(image);
    const ImageDimensions image_size = utils::dimensions_of(bgr);
    const cv::Mat full_gray = utils::to_grayscale(bgr);
    const int background = detail::estimate_background(full_gray);

    const CellRect content = detail::content_bounds(bgr);
    if (content.empty()) {
        return detail::finalize_detection({}, image_size, std::string(name()), options);
    }

    const cv::Mat roi_gray =
        full_gray(cv::Rect(content.x, content.y, content.width, content.height));
    const int roi_width = roi_gray.cols;
    const int roi_height = roi_gray.rows;

    cv::Mat difference;
    cv::absdiff(roi_gray, cv::Scalar(background), difference);
    cv::Mat foreground;
    cv::threshold(difference, foreground, 20, 255, cv::THRESH_BINARY);

    const double empty_ratio = 0.01;
    const auto horizontal_bands = detail::empty_projection_bands(foreground, true, empty_ratio);
    const auto vertical_bands = detail::empty_projection_bands(foreground, false, empty_ratio);

    std::vector<CellRect> cells = detail::cells_between_bands(
        vertical_bands, horizontal_bands, roi_width, roi_height, options.min_cell_size);
    for (auto& cell : cells) {
        cell.x += content.x;
        cell.y += content.y;
    }

    return detail::finalize_detection(std::move(cells), image_size, std::string(name()), options);
}

}  // namespace colex
