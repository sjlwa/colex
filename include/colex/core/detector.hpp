#pragma once

#include "colex/core/sequence.hpp"
#include "colex/core/types.hpp"

#include <opencv2/core.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace colex {

class GridDetector {
public:
    virtual ~GridDetector() = default;

    [[nodiscard]] virtual DetectionResult detect(const cv::Mat& image,
                                                 const DetectionOptions& options = {}) const = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

class LineGridDetector final : public GridDetector {
public:
    [[nodiscard]] DetectionResult detect(const cv::Mat& image,
                                         const DetectionOptions& options = {}) const override;
    [[nodiscard]] std::string_view name() const noexcept override;
};

class ProjectionGridDetector final : public GridDetector {
public:
    [[nodiscard]] DetectionResult detect(const cv::Mat& image,
                                         const DetectionOptions& options = {}) const override;
    [[nodiscard]] std::string_view name() const noexcept override;
};

[[nodiscard]] std::unique_ptr<GridDetector> make_detector(std::string_view name);

[[nodiscard]] DetectionResult detect_grid(const cv::Mat& image,
                                          const DetectionOptions& options = {},
                                          std::string_view strategy = "auto");

[[nodiscard]] std::vector<std::string> validate_detection(const DetectionResult& result,
                                                          const DetectionOptions& options = {});

[[nodiscard]] cv::Mat render_preview(const cv::Mat& image,
                                     const DetectionResult& result,
                                     const Sequence& sequence);

}  // namespace colex
