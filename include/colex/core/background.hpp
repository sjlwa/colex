#pragma once

#include <opencv2/core.hpp>

namespace colex {

struct BackgroundRemovalOptions {
    int tolerance = 12;
    bool feather = true;
};

[[nodiscard]] cv::Mat remove_background(const cv::Mat& image,
                                        const BackgroundRemovalOptions& options = {});

}  // namespace colex
