#pragma once

#include "colex/core/source.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace colex::cli {

struct DetectOptions {
    std::vector<colex::InputSpec> inputs;
    std::filesystem::path output;
};

struct ExtractOptions {
    std::vector<colex::InputSpec> inputs;
    std::string order_expression;
    std::filesystem::path output;
    colex::FrameFormat format = colex::FrameFormat::webp;
    bool remove_background = false;
    int background_tolerance = 12;
};

struct VideoOptions {
    std::filesystem::path input;
    std::filesystem::path output;
    int fps = 12;
};

struct ProcessOptions {
    std::filesystem::path input;
    std::filesystem::path output;
    int fps = 12;
};

int run_detect(const DetectOptions& options);
int run_extract(const ExtractOptions& options);
int run_video(const VideoOptions& options);
int run_process(const ProcessOptions& options);

}  // namespace colex::cli
