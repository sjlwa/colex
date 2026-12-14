#include "colex/core/detector.hpp"

#include "colex/utils/image.hpp"
#include "grid_utils.hpp"

#include <fmt/format.h>

#include <opencv2/imgproc.hpp>

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace colex {

std::unique_ptr<GridDetector> make_detector(std::string_view name) {
    if (name == "line") {
        return std::make_unique<LineGridDetector>();
    }
    if (name == "projection") {
        return std::make_unique<ProjectionGridDetector>();
    }
    throw std::invalid_argument(fmt::format("unknown detector strategy: {}", name));
}

DetectionResult detect_grid(const cv::Mat& image,
                            const DetectionOptions& options,
                            std::string_view strategy) {
    if (strategy == "line") {
        return LineGridDetector{}.detect(image, options);
    }
    if (strategy == "projection") {
        return ProjectionGridDetector{}.detect(image, options);
    }

    const DetectionResult projection = ProjectionGridDetector{}.detect(image, options);
    const DetectionResult line = LineGridDetector{}.detect(image, options);

    if (std::abs(projection.confidence - line.confidence) > 0.05) {
        return projection.confidence > line.confidence ? projection : line;
    }
    if (projection.cell_count() != line.cell_count()) {
        return projection.cell_count() > line.cell_count() ? projection : line;
    }
    return projection.confidence >= line.confidence ? projection : line;
}

std::vector<std::string> validate_detection(const DetectionResult& result,
                                            const DetectionOptions& options) {
    return detail::compute_warnings(result, options);
}

cv::Mat render_preview(const cv::Mat& image,
                       const DetectionResult& result,
                       const Sequence& sequence) {
    cv::Mat preview = utils::normalize_image(image).clone();

    const cv::Scalar green(0, 200, 0);
    const cv::Scalar black(0, 0, 0);

    for (const SequencedCell& entry : sequence.entries) {
        const CellRect& cell = entry.cell;
        cv::rectangle(preview, cv::Rect(cell.x, cell.y, cell.width, cell.height), green, 2);

        const std::string label = std::to_string(entry.index);
        const cv::Point origin(cell.x + 4, cell.y + 18);
        cv::putText(preview, label, origin, cv::FONT_HERSHEY_SIMPLEX, 0.5, black, 2, cv::LINE_AA);
        cv::putText(preview, label, origin, cv::FONT_HERSHEY_SIMPLEX, 0.5, green, 1, cv::LINE_AA);
    }

    const std::string header = fmt::format("{}x{} cells, confidence {:.2f}", result.rows,
                                           result.columns, result.confidence);
    const cv::Point header_origin(10, 25);
    cv::putText(preview, header, header_origin, cv::FONT_HERSHEY_SIMPLEX, 0.7, black, 3,
                cv::LINE_AA);
    cv::putText(preview, header, header_origin, cv::FONT_HERSHEY_SIMPLEX, 0.7, green, 1,
                cv::LINE_AA);

    return preview;
}

}  // namespace colex
