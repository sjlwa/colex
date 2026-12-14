#include "colex/core/detector.hpp"
#include "colex/core/extractor.hpp"
#include "colex/utils/image.hpp"

#include "helpers/collage.hpp"

#include <catch2/catch_test_macros.hpp>

#include <fmt/format.h>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

class TempDir {
public:
    TempDir() : path_(std::filesystem::temp_directory_path() / "colex_extractor_tests") {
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

std::filesystem::path prepare_collage(const TempDir& dir,
                                      const test_helpers::CollageSpec& spec,
                                      const std::string& filename = "collage.png") {
    const cv::Mat collage = test_helpers::make_collage(spec);
    const auto path = dir.path() / filename;
    REQUIRE(cv::imwrite(path.string(), collage));
    return path;
}

}  // namespace

TEST_CASE("extractor writes deterministic PNG frames matching detected cells", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{});
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);
    REQUIRE(detection.cell_count() == 6);

    const auto output_dir = dir.path() / "frames";
    const colex::ImageExtractor extractor;
    const colex::ExtractionResult result = extractor.extract(image, detection, output_dir);

    REQUIRE(result.warnings.empty());
    REQUIRE(result.frames.size() == detection.cells.size());
    for (std::size_t i = 0; i < result.frames.size(); ++i) {
        const colex::ExtractedFrame& frame = result.frames[i];
        REQUIRE(frame.index == static_cast<int>(i) + 1);
        REQUIRE(frame.cell == detection.cells[i]);
        REQUIRE(frame.file.filename().string() ==
                fmt::format("frame_{:04d}.png", static_cast<int>(i) + 1));
        REQUIRE(std::filesystem::exists(frame.file));

        const cv::Mat extracted = colex::utils::load_image(frame.file);
        const cv::Rect rect(frame.cell.x, frame.cell.y, frame.cell.width, frame.cell.height);
        const cv::Mat expected = image(rect);
        REQUIRE(extracted.size() == expected.size());
        REQUIRE(extracted.type() == expected.type());
        REQUIRE(cv::norm(extracted, expected, cv::NORM_INF) == 0.0);
    }
}

TEST_CASE("extractor builds deterministic frame filenames", "[extractor]") {
    const colex::ImageExtractor default_extractor;
    REQUIRE(default_extractor.filename_for(1).string() == "frame_0001.png");
    REQUIRE(default_extractor.filename_for(12345).string() == "frame_12345.png");

    colex::ExtractionOptions options;
    options.prefix = "img";
    options.start_index = 10;
    options.index_width = 3;
    options.extension = ".jpg";
    const colex::ImageExtractor custom(options);
    REQUIRE(custom.filename_for(7).string() == "img_007.jpg");
    REQUIRE_THROWS_AS(custom.filename_for(-1), colex::ExtractionError);
}

TEST_CASE("extractor honours start index", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{});
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);

    colex::ExtractionOptions options;
    options.start_index = 10;
    const colex::ExtractionResult result =
        colex::ImageExtractor(options).extract(image, detection, dir.path() / "frames");

    REQUIRE_FALSE(result.frames.empty());
    REQUIRE(result.frames.front().index == 10);
    REQUIRE(result.frames.front().file.filename().string() == "frame_0010.png");
}

TEST_CASE("extractor supports JPEG input and PNG output", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{}, "collage.jpg");
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);
    REQUIRE(detection.rows == 2);
    REQUIRE(detection.columns == 3);

    const colex::ExtractionResult result =
        colex::ImageExtractor{}.extract(image, detection, dir.path() / "frames");
    REQUIRE(result.frames.size() == 6);
    for (const colex::ExtractedFrame& frame : result.frames) {
        REQUIRE(frame.file.extension() == ".png");
        const cv::Mat extracted = colex::utils::load_image(frame.file);
        REQUIRE(extracted.cols == frame.cell.width);
        REQUIRE(extracted.rows == frame.cell.height);
    }
}

TEST_CASE("extractor skips invalid cells with warnings", "[extractor]") {
    TempDir dir;
    const cv::Mat image(50, 50, CV_8UC3, cv::Scalar(10, 20, 30));

    colex::DetectionResult detection;
    detection.image_size = {50, 50};
    detection.rows = 1;
    detection.columns = 3;
    detection.confidence = 0.9;
    detection.cells.push_back({0, 0, 20, 20});
    detection.cells.push_back({40, 40, 20, 20});
    detection.cells.push_back({0, 0, 0, 10});

    const colex::ExtractionResult result =
        colex::ImageExtractor{}.extract(image, detection, dir.path() / "frames");
    REQUIRE(result.frames.size() == 1);
    REQUIRE(result.warnings.size() == 2);
    REQUIRE(result.frames.front().index == 1);
    REQUIRE(std::filesystem::exists(result.frames.front().file));
}

TEST_CASE("extractor reports output directory failures", "[extractor]") {
    TempDir dir;
    const cv::Mat image(50, 50, CV_8UC3, cv::Scalar(10, 20, 30));

    colex::DetectionResult detection;
    detection.cells.push_back({0, 0, 20, 20});

    const auto blocker = dir.path() / "blocker";
    {
        std::ofstream out(blocker);
        out << "x";
    }
    REQUIRE_THROWS_AS(
        colex::ImageExtractor{}.extract(image, detection, blocker),
        colex::ExtractionError);
    REQUIRE_THROWS_AS(
        colex::ImageExtractor{}.extract(image, detection, std::filesystem::path{}),
        colex::ExtractionError);
}

TEST_CASE("extractor rejects invalid source image", "[extractor]") {
    TempDir dir;
    const cv::Mat empty;

    colex::DetectionResult detection;
    detection.cells.push_back({0, 0, 10, 10});

    REQUIRE_THROWS_AS(
        colex::ImageExtractor{}.extract(empty, detection, dir.path() / "frames"),
        colex::utils::ImageError);
}
