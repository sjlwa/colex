#include "colex/core/detector.hpp"
#include "colex/core/extractor.hpp"
#include "colex/core/sequence.hpp"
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

colex::Sequence reading_order(const colex::DetectionResult& detection) {
    return colex::SequenceManager{}.sequence(detection.cells);
}

colex::Sequence single_cell_sequence(int width = 20, int height = 20) {
    colex::Sequence sequence;
    sequence.rows = 1;
    sequence.columns = 1;
    sequence.entries.push_back({{0, 0, width, height}, 0, 0, 1});
    return sequence;
}

}  // namespace

TEST_CASE("extractor writes deterministic WebP frames matching the sequence", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{});
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);
    REQUIRE(detection.cell_count() == 6);

    const colex::Sequence sequence = reading_order(detection);
    const auto output_dir = dir.path() / "frames";
    const colex::ImageExtractor extractor;
    const colex::ExtractionResult result = extractor.extract(image, sequence, output_dir);

    REQUIRE(result.warnings.empty());
    REQUIRE(result.frames.size() == sequence.entries.size());
    for (std::size_t i = 0; i < result.frames.size(); ++i) {
        const colex::ExtractedFrame& frame = result.frames[i];
        const colex::SequencedCell& entry = sequence.entries[i];

        REQUIRE(frame.index == static_cast<int>(i) + 1);
        REQUIRE(frame.row == entry.row);
        REQUIRE(frame.column == entry.column);
        REQUIRE(frame.cell == entry.cell);
        REQUIRE(frame.file.filename().string() ==
                fmt::format("frame_{:04d}.webp", static_cast<int>(i) + 1));
        REQUIRE(std::filesystem::exists(frame.file));

        const cv::Mat extracted = colex::utils::load_image(frame.file);
        const cv::Rect rect(entry.cell.x, entry.cell.y, entry.cell.width, entry.cell.height);
        const cv::Mat expected = image(rect);
        REQUIRE(extracted.size() == expected.size());
        REQUIRE(extracted.type() == expected.type());
        REQUIRE(cv::norm(extracted, expected, cv::NORM_INF) == 0.0);
    }

    REQUIRE(result.frames.front().row == 0);
    REQUIRE(result.frames.front().column == 0);
}

TEST_CASE("extractor follows the provided sequence order", "[extractor]") {
    TempDir dir;
    cv::Mat image(100, 100, CV_8UC3, cv::Scalar(0, 0, 0));
    image(cv::Rect(10, 10, 20, 20)).setTo(cv::Scalar(0, 0, 255));
    image(cv::Rect(60, 10, 20, 20)).setTo(cv::Scalar(0, 255, 0));

    colex::Sequence sequence;
    sequence.rows = 1;
    sequence.columns = 2;
    sequence.entries.push_back({{60, 10, 20, 20}, 0, 1, 1});
    sequence.entries.push_back({{10, 10, 20, 20}, 0, 0, 2});

    const colex::ExtractionResult result =
        colex::ImageExtractor{}.extract(image, sequence, dir.path() / "frames");
    REQUIRE(result.frames.size() == 2);
    REQUIRE(result.frames.front().column == 1);

    const cv::Mat first = colex::utils::load_image(result.frames.front().file);
    REQUIRE(first.at<cv::Vec3b>(0, 0)[0] == 0);
    REQUIRE(first.at<cv::Vec3b>(0, 0)[1] == 255);
    REQUIRE(first.at<cv::Vec3b>(0, 0)[2] == 0);
}

TEST_CASE("extractor builds deterministic frame filenames", "[extractor]") {
    const colex::ImageExtractor default_extractor;
    REQUIRE(default_extractor.filename_for(1).string() == "frame_0001.webp");
    REQUIRE(default_extractor.filename_for(12345).string() == "frame_12345.webp");

    colex::ExtractionOptions options;
    options.prefix = "img";
    options.start_index = 10;
    options.index_width = 3;
    options.format = colex::FrameFormat::png;
    const colex::ImageExtractor custom(options);
    REQUIRE(custom.filename_for(7).string() == "img_007.png");
    REQUIRE_THROWS_AS(custom.filename_for(-1), colex::ExtractionError);
}

TEST_CASE("extractor honours start index", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{});
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);
    const colex::Sequence sequence = reading_order(detection);

    colex::ExtractionOptions options;
    options.start_index = 10;
    const colex::ExtractionResult result =
        colex::ImageExtractor(options).extract(image, sequence, dir.path() / "frames");

    REQUIRE_FALSE(result.frames.empty());
    REQUIRE(result.frames.front().index == 10);
    REQUIRE(result.frames.front().file.filename().string() == "frame_0010.webp");
}

TEST_CASE("extractor supports JPEG input and PNG output", "[extractor]") {
    TempDir dir;
    const auto collage_path = prepare_collage(dir, test_helpers::CollageSpec{}, "collage.jpg");
    const cv::Mat image = colex::utils::load_image(collage_path);
    const colex::DetectionResult detection = colex::detect_grid(image);
    REQUIRE(detection.rows == 2);
    REQUIRE(detection.columns == 3);

    const colex::Sequence sequence = reading_order(detection);
    colex::ExtractionOptions options;
    options.format = colex::FrameFormat::png;
    const colex::ExtractionResult result =
        colex::ImageExtractor(options).extract(image, sequence, dir.path() / "frames");
    REQUIRE(result.frames.size() == 6);
    for (const colex::ExtractedFrame& frame : result.frames) {
        REQUIRE(frame.file.extension() == ".png");
        const cv::Mat extracted = colex::utils::load_image(frame.file);
        REQUIRE(extracted.cols == frame.cell.width);
        REQUIRE(extracted.rows == frame.cell.height);
    }
}

TEST_CASE("extractor removes background from WebP frames", "[extractor][background]") {
    TempDir dir;
    cv::Mat image(30, 30, CV_8UC3, cv::Scalar(255, 255, 255));
    image(cv::Rect(10, 10, 10, 10)).setTo(cv::Scalar(0, 0, 255));
    const colex::Sequence sequence = single_cell_sequence(30, 30);

    colex::ExtractionOptions options;
    options.remove_background = true;
    const colex::ExtractionResult result =
        colex::ImageExtractor(options).extract(image, sequence, dir.path() / "frames");

    REQUIRE(result.frames.size() == 1);
    REQUIRE(result.frames.front().file.extension() == ".webp");

    const cv::Mat extracted =
        cv::imread(result.frames.front().file.string(), cv::IMREAD_UNCHANGED);
    REQUIRE(extracted.type() == CV_8UC4);
    REQUIRE(extracted.at<cv::Vec4b>(0, 0)[3] == 0);
    REQUIRE(extracted.at<cv::Vec4b>(15, 15)[3] == 255);
}

TEST_CASE("extractor removes background from PNG frames", "[extractor][background]") {
    TempDir dir;
    cv::Mat image(30, 30, CV_8UC3, cv::Scalar(255, 255, 255));
    image(cv::Rect(10, 10, 10, 10)).setTo(cv::Scalar(0, 0, 255));
    const colex::Sequence sequence = single_cell_sequence(30, 30);

    colex::ExtractionOptions options;
    options.format = colex::FrameFormat::png;
    options.remove_background = true;
    const colex::ExtractionResult result =
        colex::ImageExtractor(options).extract(image, sequence, dir.path() / "frames");

    REQUIRE(result.frames.size() == 1);
    REQUIRE(result.frames.front().file.extension() == ".png");

    const cv::Mat extracted =
        cv::imread(result.frames.front().file.string(), cv::IMREAD_UNCHANGED);
    REQUIRE(extracted.type() == CV_8UC4);
    REQUIRE(extracted.at<cv::Vec4b>(0, 0)[3] == 0);
    REQUIRE(extracted.at<cv::Vec4b>(15, 15)[3] == 255);
}

TEST_CASE("extractor skips invalid cells with warnings", "[extractor]") {
    TempDir dir;
    const cv::Mat image(50, 50, CV_8UC3, cv::Scalar(10, 20, 30));

    colex::Sequence sequence;
    sequence.rows = 1;
    sequence.columns = 3;
    sequence.entries.push_back({{0, 0, 20, 20}, 0, 0, 1});
    sequence.entries.push_back({{40, 40, 20, 20}, 0, 1, 2});
    sequence.entries.push_back({{0, 0, 0, 10}, 0, 2, 3});

    const colex::ExtractionResult result =
        colex::ImageExtractor{}.extract(image, sequence, dir.path() / "frames");
    REQUIRE(result.frames.size() == 1);
    REQUIRE(result.warnings.size() == 2);
    REQUIRE(result.frames.front().index == 1);
    REQUIRE(result.frames.front().row == 0);
    REQUIRE(result.frames.front().column == 0);
    REQUIRE(std::filesystem::exists(result.frames.front().file));
}

TEST_CASE("extractor reports output directory failures", "[extractor]") {
    TempDir dir;
    const cv::Mat image(50, 50, CV_8UC3, cv::Scalar(10, 20, 30));
    const colex::Sequence sequence = single_cell_sequence();

    const auto blocker = dir.path() / "blocker";
    {
        std::ofstream out(blocker);
        out << "x";
    }
    REQUIRE_THROWS_AS(colex::ImageExtractor{}.extract(image, sequence, blocker),
                      colex::ExtractionError);
    REQUIRE_THROWS_AS(colex::ImageExtractor{}.extract(image, sequence, std::filesystem::path{}),
                      colex::ExtractionError);
}

TEST_CASE("extractor rejects invalid source image", "[extractor]") {
    TempDir dir;
    const cv::Mat empty;
    const colex::Sequence sequence = single_cell_sequence(10, 10);

    REQUIRE_THROWS_AS(colex::ImageExtractor{}.extract(empty, sequence, dir.path() / "frames"),
                      colex::utils::ImageError);
}
