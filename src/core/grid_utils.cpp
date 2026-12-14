#include "grid_utils.hpp"

#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <opencv2/geometry/2d.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace colex::detail {
namespace {

[[nodiscard]] double clamp01(double value) {
    return std::clamp(value, 0.0, 1.0);
}

}  // namespace

int estimate_background(const cv::Mat& gray) {
    if (gray.empty()) {
        return 0;
    }

    std::array<long long, 256> histogram{};
    auto add = [&histogram](int value) {
        ++histogram[static_cast<size_t>(std::clamp(value, 0, 255))];
    };

    for (int x = 0; x < gray.cols; ++x) {
        add(gray.at<uchar>(0, x));
        if (gray.rows > 1) {
            add(gray.at<uchar>(gray.rows - 1, x));
        }
    }
    for (int y = 0; y < gray.rows; ++y) {
        add(gray.at<uchar>(y, 0));
        if (gray.cols > 1) {
            add(gray.at<uchar>(y, gray.cols - 1));
        }
    }

    long long total = 0;
    for (const long long count : histogram) {
        total += count;
    }
    const long long half = total / 2;
    long long cumulative = 0;
    for (size_t i = 0; i < histogram.size(); ++i) {
        cumulative += histogram[i];
        if (cumulative >= half) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

CellRect content_bounds(const cv::Mat& image) {
    if (image.empty()) {
        return {};
    }

    const cv::Mat normalized = utils::normalize_image(image);
    const cv::Mat gray = utils::to_grayscale(normalized);
    const int background = estimate_background(gray);

    cv::Mat difference;
    cv::absdiff(gray, cv::Scalar(background), difference);
    cv::Mat foreground;
    cv::threshold(difference, foreground, 20, 255, cv::THRESH_BINARY);

    std::vector<cv::Point> points;
    cv::findNonZero(foreground, points);
    if (points.empty()) {
        return {0, 0, normalized.cols, normalized.rows};
    }

    const cv::Rect bounds = cv::boundingRect(points);
    return {bounds.x, bounds.y, bounds.width, bounds.height};
}

double median_of(std::vector<int> values) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 != 0) {
        return static_cast<double>(values[middle]);
    }
    return 0.5 * (static_cast<double>(values[middle - 1]) + static_cast<double>(values[middle]));
}

std::vector<Band> cluster_active_runs(const std::vector<bool>& active, int merge_gap) {
    std::vector<Band> bands;
    std::size_t index = 0;
    while (index < active.size()) {
        if (!active[index]) {
            ++index;
            continue;
        }
        const int start = static_cast<int>(index);
        while (index < active.size() && active[index]) {
            ++index;
        }
        const int end = static_cast<int>(index);
        if (!bands.empty() && start - bands.back().second <= merge_gap) {
            bands.back().second = end;
        } else {
            bands.emplace_back(start, end);
        }
    }
    return bands;
}

std::vector<Band> projection_bands(const cv::Mat& mask,
                                   bool rows,
                                   double ratio_threshold,
                                   int merge_gap) {
    if (mask.empty()) {
        return {};
    }

    cv::Mat binary;
    cv::threshold(mask, binary, 0, 1, cv::THRESH_BINARY);

    cv::Mat reduced;
    cv::reduce(binary, reduced, rows ? 1 : 0, cv::REDUCE_SUM, CV_32S);

    const int count = rows ? mask.rows : mask.cols;
    const int denominator = rows ? mask.cols : mask.rows;
    std::vector<bool> active(static_cast<std::size_t>(count), false);
    for (int i = 0; i < count; ++i) {
        const int value = rows ? reduced.at<int>(i, 0) : reduced.at<int>(0, i);
        active[static_cast<std::size_t>(i)] =
            static_cast<double>(value) >= ratio_threshold * static_cast<double>(denominator);
    }
    return cluster_active_runs(active, merge_gap);
}

std::vector<Band> empty_projection_bands(const cv::Mat& foreground,
                                         bool rows,
                                         double empty_ratio) {
    if (foreground.empty()) {
        return {};
    }

    cv::Mat binary;
    cv::threshold(foreground, binary, 0, 1, cv::THRESH_BINARY);

    cv::Mat reduced;
    cv::reduce(binary, reduced, rows ? 1 : 0, cv::REDUCE_SUM, CV_32S);

    const int count = rows ? foreground.rows : foreground.cols;
    const int denominator = rows ? foreground.cols : foreground.rows;
    std::vector<bool> empty(static_cast<std::size_t>(count), false);
    for (int i = 0; i < count; ++i) {
        const int value = rows ? reduced.at<int>(i, 0) : reduced.at<int>(0, i);
        empty[static_cast<std::size_t>(i)] =
            static_cast<double>(value) <= empty_ratio * static_cast<double>(denominator);
    }
    return cluster_active_runs(empty, 0);
}

std::vector<CellRect> cells_between_bands(const std::vector<Band>& xbands,
                                          const std::vector<Band>& ybands,
                                          int width,
                                          int height,
                                          int min_size) {
    auto gaps = [min_size](const std::vector<Band>& bands, int limit) {
        std::vector<Band> result;
        int previous_end = 0;
        for (const auto& band : bands) {
            const int start = std::clamp(band.first, 0, limit);
            const int end = std::clamp(band.second, 0, limit);
            if (start > previous_end && start - previous_end >= min_size) {
                result.emplace_back(previous_end, start);
            }
            previous_end = std::max(previous_end, end);
        }
        if (limit > previous_end && limit - previous_end >= min_size) {
            result.emplace_back(previous_end, limit);
        }
        return result;
    };

    const std::vector<Band> xs = gaps(xbands, width);
    const std::vector<Band> ys = gaps(ybands, height);

    std::vector<CellRect> cells;
    cells.reserve(xs.size() * ys.size());
    for (const auto& [x0, x1] : xs) {
        for (const auto& [y0, y1] : ys) {
            cells.push_back({x0, y0, x1 - x0, y1 - y0});
        }
    }
    return cells;
}

void sort_reading_order(std::vector<CellRect>& cells) {
    if (cells.empty()) {
        return;
    }

    std::vector<int> heights;
    heights.reserve(cells.size());
    for (const auto& cell : cells) {
        heights.push_back(cell.height);
    }
    const int tolerance = std::max(2, static_cast<int>(median_of(heights) * 0.5));

    std::sort(cells.begin(), cells.end(), [](const CellRect& left, const CellRect& right) {
        if (left.y != right.y) {
            return left.y < right.y;
        }
        return left.x < right.x;
    });

    std::size_t start = 0;
    while (start < cells.size()) {
        const int row_y = cells[start].y;
        std::size_t end = start + 1;
        while (end < cells.size() && std::abs(cells[end].y - row_y) <= tolerance) {
            ++end;
        }
        std::sort(cells.begin() + static_cast<std::ptrdiff_t>(start),
                  cells.begin() + static_cast<std::ptrdiff_t>(end),
                  [](const CellRect& left, const CellRect& right) { return left.x < right.x; });
        start = end;
    }
}

std::pair<int, int> infer_grid_shape(const std::vector<CellRect>& cells) {
    if (cells.empty()) {
        return {0, 0};
    }

    auto count_clusters = [](std::vector<int> coordinates, int tolerance) {
        std::sort(coordinates.begin(), coordinates.end());
        int count = 0;
        int previous = 0;
        bool first = true;
        for (const int value : coordinates) {
            if (first || value - previous > tolerance) {
                ++count;
                previous = value;
                first = false;
            }
        }
        return count;
    };

    std::vector<int> heights;
    std::vector<int> widths;
    std::vector<int> ys;
    std::vector<int> xs;
    heights.reserve(cells.size());
    widths.reserve(cells.size());
    ys.reserve(cells.size());
    xs.reserve(cells.size());
    for (const auto& cell : cells) {
        heights.push_back(cell.height);
        widths.push_back(cell.width);
        ys.push_back(cell.y);
        xs.push_back(cell.x);
    }

    const int height_tolerance = std::max(2, static_cast<int>(median_of(heights) * 0.5));
    const int width_tolerance = std::max(2, static_cast<int>(median_of(widths) * 0.5));
    return {count_clusters(ys, height_tolerance), count_clusters(xs, width_tolerance)};
}

std::vector<std::string> compute_warnings(const DetectionResult& result,
                                          const DetectionOptions& options) {
    std::vector<std::string> warnings;

    if (result.cells.empty()) {
        warnings.emplace_back("no cells detected");
        return warnings;
    }

    for (std::size_t i = 0; i < result.cells.size(); ++i) {
        const CellRect& cell = result.cells[i];
        if (cell.empty()) {
            warnings.push_back(fmt::format("cell {} has invalid dimensions", i));
        }
        if (cell.x < 0 || cell.y < 0 || cell.right() > result.image_size.width ||
            cell.bottom() > result.image_size.height) {
            warnings.push_back(fmt::format("cell {} exceeds image bounds", i));
        }
        if (cell.width < options.min_cell_size || cell.height < options.min_cell_size) {
            warnings.push_back(fmt::format("cell {} is smaller than the minimum cell size", i));
        }
    }

    if (result.cells.size() <= 1024) {
        int overlap_count = 0;
        for (std::size_t i = 0; i < result.cells.size(); ++i) {
            for (std::size_t j = i + 1; j < result.cells.size(); ++j) {
                if (result.cells[i].intersects(result.cells[j])) {
                    ++overlap_count;
                }
            }
        }
        if (overlap_count > 0) {
            warnings.push_back(
                fmt::format("detected {} overlapping cell pair(s)", overlap_count));
        }
    }

    if (result.rows > 0 && result.columns > 0 &&
        static_cast<std::size_t>(result.rows) * static_cast<std::size_t>(result.columns) !=
            result.cell_count()) {
        warnings.push_back(fmt::format("detected {} cells but grid {}x{} implies {}", result.cell_count(),
                                       result.rows, result.columns, result.rows * result.columns));
    }

    if (result.confidence < options.min_confidence) {
        warnings.push_back(fmt::format("detection confidence {:.2f} is below threshold {:.2f}",
                                       result.confidence, options.min_confidence));
    }

    return warnings;
}

DetectionResult finalize_detection(std::vector<CellRect> cells,
                                   ImageDimensions image_size,
                                   std::string strategy,
                                   const DetectionOptions& options) {
    DetectionResult result;
    result.image_size = image_size;
    result.strategy = std::move(strategy);

    const CellRect image_bounds{0, 0, image_size.width, image_size.height};
    std::vector<CellRect> filtered;
    filtered.reserve(cells.size());
    for (CellRect cell : cells) {
        if (cell.empty()) {
            continue;
        }
        if (cell.x < 0 || cell.y < 0 || cell.right() > image_size.width ||
            cell.bottom() > image_size.height) {
            cell = cell.intersection(image_bounds);
        }
        if (cell.width < options.min_cell_size || cell.height < options.min_cell_size) {
            continue;
        }
        filtered.push_back(cell);
    }

    if (filtered.size() > static_cast<std::size_t>(options.max_cells)) {
        filtered.resize(static_cast<std::size_t>(options.max_cells));
    }

    std::sort(filtered.begin(), filtered.end(), [](const CellRect& left, const CellRect& right) {
        if (left.y != right.y) {
            return left.y < right.y;
        }
        if (left.x != right.x) {
            return left.x < right.x;
        }
        if (left.width != right.width) {
            return left.width < right.width;
        }
        return left.height < right.height;
    });
    filtered.erase(std::unique(filtered.begin(), filtered.end()), filtered.end());

    if (filtered.empty()) {
        result.confidence = 0.0;
        result.warnings = compute_warnings(result, options);
        return result;
    }

    result.cells = std::move(filtered);
    sort_reading_order(result.cells);

    const auto [rows, columns] = infer_grid_shape(result.cells);
    result.rows = rows;
    result.columns = columns;

    double sum_width = 0.0;
    double sum_height = 0.0;
    double sum_area = 0.0;
    int min_x = result.cells.front().x;
    int min_y = result.cells.front().y;
    int max_x = result.cells.front().right();
    int max_y = result.cells.front().bottom();
    for (const auto& cell : result.cells) {
        sum_width += static_cast<double>(cell.width);
        sum_height += static_cast<double>(cell.height);
        sum_area += static_cast<double>(cell.area());
        min_x = std::min(min_x, cell.x);
        min_y = std::min(min_y, cell.y);
        max_x = std::max(max_x, cell.right());
        max_y = std::max(max_y, cell.bottom());
    }

    const double count = static_cast<double>(result.cells.size());
    const double mean_width = sum_width / count;
    const double mean_height = sum_height / count;

    double variance_width = 0.0;
    double variance_height = 0.0;
    for (const auto& cell : result.cells) {
        const double dw = static_cast<double>(cell.width) - mean_width;
        const double dh = static_cast<double>(cell.height) - mean_height;
        variance_width += dw * dw;
        variance_height += dh * dh;
    }
    variance_width /= count;
    variance_height /= count;

    const double cv_width = mean_width > 0.0 ? std::sqrt(variance_width) / mean_width : 1.0;
    const double cv_height = mean_height > 0.0 ? std::sqrt(variance_height) / mean_height : 1.0;
    const double uniformity = clamp01(1.0 - 0.5 * (cv_width + cv_height));

    const double grid_area =
        static_cast<double>(max_x - min_x) * static_cast<double>(max_y - min_y);
    const double coverage = grid_area > 0.0 ? clamp01(sum_area / grid_area) : 0.0;

    const double implied_cells =
        rows > 0 && columns > 0 ? static_cast<double>(rows) * static_cast<double>(columns) : 0.0;
    const double count_consistency =
        implied_cells > 0.0 && static_cast<double>(result.cells.size()) == implied_cells ? 1.0 : 0.0;

    double confidence = 0.40 * coverage + 0.35 * uniformity + 0.25 * count_consistency;
    if (result.cells.size() < 2) {
        confidence = std::min(confidence, 0.4);
    }
    result.confidence = clamp01(confidence);
    result.warnings = compute_warnings(result, options);
    return result;
}

}  // namespace colex::detail
