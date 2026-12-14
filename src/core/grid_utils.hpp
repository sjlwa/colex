#pragma once

#include "colex/core/types.hpp"

#include <opencv2/core.hpp>

#include <string>
#include <utility>
#include <vector>

namespace colex::detail {

using Band = std::pair<int, int>;

[[nodiscard]] int estimate_background(const cv::Mat& gray);
[[nodiscard]] CellRect content_bounds(const cv::Mat& image);

[[nodiscard]] double median_of(std::vector<int> values);

[[nodiscard]] std::vector<Band> cluster_active_runs(const std::vector<bool>& active, int merge_gap);

[[nodiscard]] std::vector<Band> projection_bands(const cv::Mat& mask,
                                                 bool rows,
                                                 double ratio_threshold,
                                                 int merge_gap);

[[nodiscard]] std::vector<Band> empty_projection_bands(const cv::Mat& foreground,
                                                       bool rows,
                                                       double empty_ratio);

[[nodiscard]] std::vector<CellRect> cells_between_bands(const std::vector<Band>& xbands,
                                                        const std::vector<Band>& ybands,
                                                        int width,
                                                        int height,
                                                        int min_size);

void sort_reading_order(std::vector<CellRect>& cells);

[[nodiscard]] std::pair<int, int> infer_grid_shape(const std::vector<CellRect>& cells);

[[nodiscard]] std::vector<std::string> compute_warnings(const DetectionResult& result,
                                                        const DetectionOptions& options);

[[nodiscard]] DetectionResult finalize_detection(std::vector<CellRect> cells,
                                                 ImageDimensions image_size,
                                                 std::string strategy,
                                                 const DetectionOptions& options);

}  // namespace colex::detail
