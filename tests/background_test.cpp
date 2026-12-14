#include "colex/core/background.hpp"

#include <catch2/catch_test_macros.hpp>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <stdexcept>

TEST_CASE("remove_background clears border-connected background", "[background]") {
    cv::Mat image(30, 30, CV_8UC3, cv::Scalar(255, 255, 255));
    image(cv::Rect(10, 10, 10, 10)).setTo(cv::Scalar(0, 0, 255));

    colex::BackgroundRemovalOptions options;
    options.feather = false;
    const cv::Mat result = colex::remove_background(image, options);

    REQUIRE(result.type() == CV_8UC4);
    REQUIRE(result.at<cv::Vec4b>(0, 0)[3] == 0);
    REQUIRE(result.at<cv::Vec4b>(15, 15)[3] == 255);
    REQUIRE(result.at<cv::Vec4b>(15, 15)[2] == 255);
}

TEST_CASE("remove_background keeps enclosed background-colored regions", "[background]") {
    cv::Mat image(30, 30, CV_8UC3, cv::Scalar(255, 255, 255));
    cv::rectangle(image, cv::Rect(5, 5, 20, 20), cv::Scalar(0, 0, 255), cv::FILLED);
    cv::rectangle(image, cv::Rect(10, 10, 10, 10), cv::Scalar(255, 255, 255), cv::FILLED);

    colex::BackgroundRemovalOptions options;
    options.feather = false;
    const cv::Mat result = colex::remove_background(image, options);

    REQUIRE(result.at<cv::Vec4b>(0, 0)[3] == 0);
    REQUIRE(result.at<cv::Vec4b>(15, 15)[3] == 255);
}

TEST_CASE("remove_background preserves existing alpha", "[background]") {
    cv::Mat image(20, 20, CV_8UC4, cv::Scalar(255, 255, 255, 255));
    image(cv::Rect(5, 5, 10, 10)).setTo(cv::Scalar(0, 0, 255, 128));

    colex::BackgroundRemovalOptions options;
    options.feather = false;
    const cv::Mat result = colex::remove_background(image, options);

    REQUIRE(result.at<cv::Vec4b>(0, 0)[3] == 0);
    REQUIRE(result.at<cv::Vec4b>(10, 10)[3] == 128);
}

TEST_CASE("remove_background rejects invalid tolerance", "[background][error]") {
    const cv::Mat image(10, 10, CV_8UC3, cv::Scalar(255, 255, 255));

    colex::BackgroundRemovalOptions options;
    options.tolerance = -1;
    REQUIRE_THROWS_AS(colex::remove_background(image, options), std::invalid_argument);

    options.tolerance = 256;
    REQUIRE_THROWS_AS(colex::remove_background(image, options), std::invalid_argument);
}
