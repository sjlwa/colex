#include "colex/core/detector.hpp"
#include "colex/core/sequence.hpp"

#include "helpers/collage.hpp"

#include <catch2/catch_test_macros.hpp>

#include <opencv2/core.hpp>

#include <stdexcept>
#include <vector>

namespace {

using test_helpers::CollageSpec;
using test_helpers::make_collage;

void require_grid(const colex::DetectionResult& result, int rows, int columns) {
    REQUIRE(result.rows == rows);
    REQUIRE(result.columns == columns);
    REQUIRE(result.cell_count() == static_cast<std::size_t>(rows * columns));
    REQUIRE(result.confidence >= 0.5);
}

}  // namespace

TEST_CASE("line detector finds a grid with white separators", "[detector][line]") {
    const cv::Mat collage = make_collage(CollageSpec{});
    const colex::DetectionResult result = colex::LineGridDetector{}.detect(collage);
    require_grid(result, 2, 3);
}

TEST_CASE("projection detector handles white and black separators", "[detector][projection]") {
    CollageSpec white;
    white.background = {255, 255, 255};
    require_grid(colex::ProjectionGridDetector{}.detect(make_collage(white)), 2, 3);

    CollageSpec black;
    black.background = {0, 0, 0};
    require_grid(colex::ProjectionGridDetector{}.detect(make_collage(black)), 2, 3);
}

TEST_CASE("auto detection handles uneven margins", "[detector][auto]") {
    CollageSpec spec;
    spec.left = 12;
    spec.right = 40;
    spec.top = 7;
    spec.bottom = 33;
    spec.gap_x = 5;
    spec.gap_y = 9;
    require_grid(colex::detect_grid(make_collage(spec)), 2, 3);
}

TEST_CASE("auto detection handles varying cell sizes", "[detector][auto]") {
    CollageSpec spec;
    spec.column_widths = {45, 60, 52};
    spec.row_heights = {34, 48};
    spec.gap_x = 6;
    spec.gap_y = 7;
    require_grid(colex::detect_grid(make_collage(spec)), 2, 3);
}

TEST_CASE("auto detection handles adjacent cells without separators", "[detector][auto]") {
    CollageSpec spec;
    spec.gap_x = 0;
    spec.gap_y = 0;
    spec.left = 10;
    spec.right = 10;
    spec.top = 10;
    spec.bottom = 10;
    require_grid(colex::detect_grid(make_collage(spec)), 2, 3);
}

TEST_CASE("detectors handle single row and single column grids", "[detector]") {
    CollageSpec single_row;
    single_row.row_heights = {50};
    single_row.column_widths = {40, 55, 48};
    require_grid(colex::detect_grid(make_collage(single_row)), 1, 3);

    CollageSpec single_column;
    single_column.column_widths = {50};
    single_column.row_heights = {40, 60};
    require_grid(colex::detect_grid(make_collage(single_column)), 2, 1);
}

TEST_CASE("render_preview draws detected cells", "[detector][preview]") {
    const cv::Mat collage = make_collage(CollageSpec{});
    const colex::DetectionResult result = colex::detect_grid(collage);
    const colex::Sequence sequence = colex::SequenceManager{}.sequence(result.cells);
    const cv::Mat preview = colex::render_preview(collage, result, sequence);

    REQUIRE(preview.size() == collage.size());
    REQUIRE(preview.type() == CV_8UC3);
    REQUIRE(cv::norm(preview, collage, cv::NORM_INF) > 0.0);
}

TEST_CASE("validate_detection reports structural problems", "[detector][validation]") {
    colex::DetectionResult result;
    result.image_size = {100, 100};
    result.rows = 1;
    result.columns = 2;
    result.confidence = 0.9;
    result.cells.push_back({0, 0, 200, 50});
    result.cells.push_back({10, 10, 40, 40});
    result.cells.push_back({20, 15, 40, 40});

    const std::vector<std::string> warnings = colex::validate_detection(result);
    REQUIRE_FALSE(warnings.empty());
}

TEST_CASE("validate_detection flags low confidence", "[detector][validation]") {
    colex::DetectionResult result;
    result.image_size = {100, 100};
    result.rows = 1;
    result.columns = 1;
    result.confidence = 0.2;
    result.cells.push_back({0, 0, 100, 100});

    const std::vector<std::string> warnings = colex::validate_detection(result);
    REQUIRE_FALSE(warnings.empty());
}

TEST_CASE("make_detector resolves known strategies", "[detector]") {
    REQUIRE(colex::make_detector("line") != nullptr);
    REQUIRE(colex::make_detector("projection") != nullptr);
    REQUIRE_THROWS_AS(colex::make_detector("unknown"), std::invalid_argument);
}
