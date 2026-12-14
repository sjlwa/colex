#pragma once

#include "colex/core/sequence.hpp"
#include "colex/core/types.hpp"

#include <opencv2/core.hpp>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace colex {

class ExtractionError : public std::runtime_error {
public:
    explicit ExtractionError(const std::string& message) : std::runtime_error(message) {}
};

enum class FrameFormat {
    webp,
    png,
};

struct ExtractionOptions {
    std::string prefix = "frame";
    int start_index = 1;
    int index_width = 4;
    FrameFormat format = FrameFormat::webp;
    bool remove_background = false;
    int background_tolerance = 12;
};

struct FrameCrop {
    int index = 0;
    int row = 0;
    int column = 0;
    CellRect cell;
};

struct ExtractedFrame {
    int index = 0;
    int row = 0;
    int column = 0;
    CellRect cell;
    std::filesystem::path file;
};

struct ExtractionResult {
    std::vector<ExtractedFrame> frames;
    std::vector<std::string> warnings;
};

class ImageExtractor {
public:
    explicit ImageExtractor(ExtractionOptions options = {});

    [[nodiscard]] std::filesystem::path filename_for(int index) const;

    [[nodiscard]] ExtractionResult extract(const cv::Mat& image,
                                           const Sequence& sequence,
                                           const std::filesystem::path& output_directory) const;

    [[nodiscard]] ExtractionResult extract_frames(
        const cv::Mat& image,
        const std::vector<FrameCrop>& frames,
        const std::filesystem::path& output_directory) const;

private:
    ExtractionOptions options_;
};

}  // namespace colex
