#pragma once

#include <filesystem>

namespace colex::cli {

struct DetectOptions {
    std::filesystem::path input;
    std::filesystem::path output;
};

struct ExtractOptions {
    std::filesystem::path input;
    std::filesystem::path output;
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
