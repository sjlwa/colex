#include "colex/utils/image.hpp"

#include <catch2/catch_test_macros.hpp>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <filesystem>
#include <fstream>

namespace {

class TempDir {
public:
    TempDir() : path_(std::filesystem::temp_directory_path() / "colex_image_tests") {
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

cv::Mat make_bgr_image() {
    cv::Mat image(30, 40, CV_8UC3, cv::Scalar(10, 20, 30));
    image.at<cv::Vec3b>(5, 7) = cv::Vec3b{1, 2, 3};
    return image;
}

}  // namespace

TEST_CASE("save_image and load_image round-trip BGR pixels", "[image]") {
    TempDir dir;
    const cv::Mat original = make_bgr_image();
    const auto path = dir.path() / "nested" / "input.png";

    colex::utils::save_image(path, original);
    REQUIRE(std::filesystem::exists(path));

    const cv::Mat loaded = colex::utils::load_image(path);
    REQUIRE(loaded.cols == 40);
    REQUIRE(loaded.rows == 30);
    REQUIRE(loaded.type() == CV_8UC3);

    const cv::Vec3b pixel = loaded.at<cv::Vec3b>(5, 7);
    REQUIRE(pixel[0] == 1);
    REQUIRE(pixel[1] == 2);
    REQUIRE(pixel[2] == 3);
}

TEST_CASE("load_image converts grayscale and BGRA to BGR", "[image]") {
    TempDir dir;

    const cv::Mat gray(20, 25, CV_8UC1, cv::Scalar(128));
    const auto gray_path = dir.path() / "gray.png";
    REQUIRE(cv::imwrite(gray_path.string(), gray));

    const cv::Mat loaded_gray = colex::utils::load_image(gray_path);
    REQUIRE(loaded_gray.type() == CV_8UC3);
    REQUIRE(loaded_gray.cols == 25);
    REQUIRE(loaded_gray.rows == 20);

    const cv::Mat bgra(10, 12, CV_8UC4, cv::Scalar(1, 2, 3, 255));
    const auto bgra_path = dir.path() / "bgra.png";
    REQUIRE(cv::imwrite(bgra_path.string(), bgra));

    const cv::Mat loaded_bgra = colex::utils::load_image(bgra_path);
    REQUIRE(loaded_bgra.type() == CV_8UC3);
}

TEST_CASE("load_image rejects missing and undecodable files", "[image]") {
    TempDir dir;

    REQUIRE_THROWS_AS(colex::utils::load_image(dir.path() / "missing.png"),
                      colex::utils::ImageError);

    const auto bad_path = dir.path() / "bad.png";
    {
        std::ofstream out(bad_path);
        out << "not an image";
    }
    REQUIRE_THROWS_AS(colex::utils::load_image(bad_path), colex::utils::ImageError);
}

TEST_CASE("validate_image rejects empty and unsupported matrices", "[image]") {
    const cv::Mat empty;
    REQUIRE_FALSE(colex::utils::is_valid_image(empty));
    REQUIRE_THROWS_AS(colex::utils::validate_image(empty), colex::utils::ImageError);

    const cv::Mat two_channel(4, 4, CV_8UC2);
    REQUIRE_FALSE(colex::utils::is_valid_image(two_channel));

    REQUIRE(colex::utils::is_valid_image(make_bgr_image()));
}

TEST_CASE("normalize_image converts 16-bit grayscale to 8-bit BGR", "[image]") {
    const cv::Mat image(4, 5, CV_16UC1, cv::Scalar(65535));

    const cv::Mat normalized = colex::utils::normalize_image(image);
    REQUIRE(normalized.type() == CV_8UC3);
    REQUIRE(normalized.at<cv::Vec3b>(0, 0)[0] == 255);
}

TEST_CASE("to_grayscale produces a single channel image", "[image]") {
    const cv::Mat image = make_bgr_image();

    const cv::Mat gray = colex::utils::to_grayscale(image);
    REQUIRE(gray.type() == CV_8UC1);
    REQUIRE(gray.size() == image.size());
}

TEST_CASE("gaussian_blur preserves size and validates kernel", "[image]") {
    const cv::Mat image = make_bgr_image();

    const cv::Mat blurred = colex::utils::gaussian_blur(image, 3);
    REQUIRE(blurred.size() == image.size());
    REQUIRE(blurred.type() == image.type());

    REQUIRE_THROWS_AS(colex::utils::gaussian_blur(image, 2), colex::utils::ImageError);
    REQUIRE_THROWS_AS(colex::utils::gaussian_blur(image, -1), colex::utils::ImageError);
}

TEST_CASE("dimensions_of reports matrix size", "[image]") {
    const cv::Mat image = make_bgr_image();

    const colex::ImageDimensions dimensions = colex::utils::dimensions_of(image);
    REQUIRE(dimensions.width == 40);
    REQUIRE(dimensions.height == 30);
}
