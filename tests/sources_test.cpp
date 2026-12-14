#include "colex/core/source.hpp"

#include "colex/utils/image.hpp"

#include "helpers/collage.hpp"

#include <catch2/catch_test_macros.hpp>

#include <fmt/format.h>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace {

class TempDir {
public:
    TempDir() : path_(std::filesystem::temp_directory_path() / "colex_sources_tests") {
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

test_helpers::CollageSpec spec_for(int width, int height, int count) {
    test_helpers::CollageSpec spec;
    spec.column_widths.assign(static_cast<std::size_t>(count), width);
    spec.row_heights = {height};
    spec.gap_x = 4;
    spec.gap_y = 4;
    spec.left = 4;
    spec.top = 4;
    spec.right = 4;
    spec.bottom = 4;
    return spec;
}

std::filesystem::path prepare_collage(const TempDir& dir,
                                      const test_helpers::CollageSpec& spec,
                                      const std::string& filename) {
    const cv::Mat image = test_helpers::make_collage(spec);
    const auto path = dir.path() / filename;
    REQUIRE(cv::imwrite(path.string(), image));
    return path;
}

std::vector<colex::NamedSequence> to_named(const std::vector<colex::DetectedSource>& sources) {
    std::vector<colex::NamedSequence> named;
    named.reserve(sources.size());
    for (const colex::DetectedSource& source : sources) {
        named.push_back({source.input.name, source.sequence});
    }
    return named;
}

std::string describe(const colex::GlobalSequence& sequence) {
    std::string result;
    for (const colex::GlobalFrame& frame : sequence.frames) {
        if (!result.empty()) {
            result += ' ';
        }
        result += frame.source_name;
        result += ':';
        result += std::to_string(frame.source_frame);
    }
    return result;
}

void require_dimensions(const std::filesystem::path& file, int width, int height) {
    const cv::Mat image = colex::utils::load_image(file);
    REQUIRE(image.cols == width);
    REQUIRE(image.rows == height);
}

}  // namespace

TEST_CASE("detect_sources detects each collage and preserves input order", "[source][multi]") {
    TempDir dir;
    const auto path_a = prepare_collage(dir, spec_for(20, 20, 2), "a.png");
    const auto path_b = prepare_collage(dir, spec_for(30, 26, 2), "b.png");

    const std::vector<colex::InputSpec> inputs = {{"a", path_a}, {"b", path_b}};
    const std::vector<colex::DetectedSource> sources = colex::detect_sources(inputs);

    REQUIRE(sources.size() == 2);
    REQUIRE(sources[0].input.name == "a");
    REQUIRE(sources[0].detection.rows == 1);
    REQUIRE(sources[0].detection.columns == 2);
    REQUIRE(sources[0].sequence.size() == 2);
    REQUIRE(sources[1].input.name == "b");
    REQUIRE(sources[1].detection.rows == 1);
    REQUIRE(sources[1].detection.columns == 2);
    REQUIRE(sources[1].sequence.size() == 2);

    const colex::GlobalSequence global =
        colex::OrderExpression::parse("(interleave a b)").evaluate(to_named(sources));
    REQUIRE(describe(global) == "a:1 b:1 a:2 b:2");
    REQUIRE(colex::validate_global_sequence(global, sources).empty());

    const auto output = dir.path() / "frames";
    const colex::ExtractionResult extracted =
        colex::extract_sources(sources, global, {}, output);

    REQUIRE(extracted.frames.size() == 4);
    for (std::size_t i = 0; i < extracted.frames.size(); ++i) {
        REQUIRE(extracted.frames[i].index == static_cast<int>(i) + 1);
        REQUIRE(extracted.frames[i].file.filename().string() ==
                fmt::format("frame_{:04d}.webp", static_cast<int>(i) + 1));
        REQUIRE(std::filesystem::exists(extracted.frames[i].file));
    }

    require_dimensions(extracted.frames[0].file, 20, 20);
    require_dimensions(extracted.frames[1].file, 30, 26);
    require_dimensions(extracted.frames[2].file, 20, 20);
    require_dimensions(extracted.frames[3].file, 30, 26);
}

TEST_CASE("extract_sources follows nested expressions with unequal frame counts",
          "[source][multi]") {
    TempDir dir;
    const auto path_a = prepare_collage(dir, spec_for(20, 20, 3), "a.png");
    const auto path_b = prepare_collage(dir, spec_for(30, 26, 2), "b.png");
    const auto path_c = prepare_collage(dir, spec_for(40, 34, 2), "c.png");

    const std::vector<colex::InputSpec> inputs = {
        {"a", path_a},
        {"b", path_b},
        {"c", path_c},
    };
    const std::vector<colex::DetectedSource> sources = colex::detect_sources(inputs);

    const colex::GlobalSequence global =
        colex::OrderExpression::parse("(concat (interleave a b) c)").evaluate(to_named(sources));
    REQUIRE(describe(global) == "a:1 b:1 a:2 b:2 a:3 c:1 c:2");

    const colex::ExtractionResult extracted =
        colex::extract_sources(sources, global, {}, dir.path() / "frames");

    REQUIRE(extracted.frames.size() == 7);
    require_dimensions(extracted.frames[0].file, 20, 20);
    require_dimensions(extracted.frames[1].file, 30, 26);
    require_dimensions(extracted.frames[2].file, 20, 20);
    require_dimensions(extracted.frames[3].file, 30, 26);
    require_dimensions(extracted.frames[4].file, 20, 20);
    require_dimensions(extracted.frames[5].file, 40, 34);
    require_dimensions(extracted.frames[6].file, 40, 34);
}

TEST_CASE("detect_sources reports missing and undetectable inputs", "[source][multi][error]") {
    TempDir dir;
    const auto missing = dir.path() / "missing.png";
    const std::vector<colex::InputSpec> missing_inputs = {{"missing", missing}};
    try {
        (void)colex::detect_sources(missing_inputs);
        FAIL("expected source load error");
    } catch (const colex::SourceError& error) {
        REQUIRE(std::string(error.what()).find("missing") != std::string::npos);
    }

    const auto blank_path = dir.path() / "blank.png";
    REQUIRE(cv::imwrite(blank_path.string(), cv::Mat(10, 10, CV_8UC3, cv::Scalar(0, 0, 0))));
    const std::vector<colex::InputSpec> blank_inputs = {{"blank", blank_path}};
    try {
        (void)colex::detect_sources(blank_inputs);
        FAIL("expected no-grid error");
    } catch (const colex::SourceError& error) {
        REQUIRE(std::string(error.what()).find("no grid detected") != std::string::npos);
    }

    const auto path = prepare_collage(dir, spec_for(20, 20, 2), "low.png");
    colex::DetectionOptions options;
    options.min_confidence = 1.01;
    const std::vector<colex::InputSpec> low_inputs = {{"low", path}};
    try {
        (void)colex::detect_sources(low_inputs, options);
        FAIL("expected low-confidence error");
    } catch (const colex::SourceError& error) {
        REQUIRE(std::string(error.what()).find("confidence") != std::string::npos);
    }
}

TEST_CASE("validate_global_sequence reports structural problems", "[source][multi][validation]") {
    TempDir dir;
    const auto path_a = prepare_collage(dir, spec_for(20, 20, 2), "a.png");
    const auto path_b = prepare_collage(dir, spec_for(30, 26, 2), "b.png");
    const std::vector<colex::InputSpec> inputs = {{"a", path_a}, {"b", path_b}};
    const std::vector<colex::DetectedSource> sources = colex::detect_sources(inputs);

    const colex::GlobalSequence global =
        colex::OrderExpression::parse("(interleave a b)").evaluate(to_named(sources));
    REQUIRE(colex::validate_global_sequence(global, sources).empty());

    colex::GlobalSequence broken = global;
    broken.frames[0].index = 5;
    broken.frames[1].source_position = 42;
    broken.frames[2].source_frame = 99;
    broken.frames[3].cell = {1000, 1000, 5, 5};

    const std::vector<std::string> warnings = colex::validate_global_sequence(broken, sources);
    REQUIRE(warnings.size() >= 4);

    REQUIRE(colex::validate_global_sequence(colex::GlobalSequence{}, sources).size() == 1);
}
