#include "colex/core/extractor.hpp"

#include "colex/core/background.hpp"
#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <opencv2/core.hpp>

#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace colex {
namespace {

std::string extension_for(FrameFormat format) {
    switch (format) {
        case FrameFormat::webp:
            return ".webp";
        case FrameFormat::png:
            return ".png";
    }
    throw ExtractionError("unsupported frame format");
}

void validate_options(const ExtractionOptions& options) {
    if (options.background_tolerance < 0 || options.background_tolerance > 255) {
        throw ExtractionError(fmt::format(
            "background tolerance must be between 0 and 255, got {}",
            options.background_tolerance));
    }
}

void prepare_output_directory(const std::filesystem::path& output_directory) {
    if (output_directory.empty()) {
        throw ExtractionError("output directory must not be empty");
    }

    std::error_code error;
    std::filesystem::create_directories(output_directory, error);
    if (error) {
        throw ExtractionError(fmt::format("failed to create output directory '{}': {}",
                                          output_directory.string(), error.message()));
    }
    if (!std::filesystem::is_directory(output_directory)) {
        throw ExtractionError(
            fmt::format("output path '{}' is not a directory", output_directory.string()));
    }
}

bool can_extract(const CellRect& cell, ImageDimensions dimensions, const std::string& label,
                 std::vector<std::string>& warnings) {
    if (cell.empty()) {
        warnings.push_back(fmt::format("skipping {} with invalid dimensions", label));
        return false;
    }
    if (cell.x < 0 || cell.y < 0 || cell.right() > dimensions.width ||
        cell.bottom() > dimensions.height) {
        warnings.push_back(fmt::format(
            "skipping {}: rectangle ({}, {}, {}x{}) exceeds image bounds {}x{}", label, cell.x,
            cell.y, cell.width, cell.height, dimensions.width, dimensions.height));
        return false;
    }
    return true;
}

void write_frame(const cv::Mat& image, const CellRect& cell, int index, int row, int column,
                 const std::filesystem::path& output_directory, const ImageExtractor& extractor,
                 const ExtractionOptions& options, ExtractionResult& result) {
    cv::Mat crop = image(cv::Rect(cell.x, cell.y, cell.width, cell.height)).clone();
    if (options.remove_background) {
        BackgroundRemovalOptions background_options;
        background_options.tolerance = options.background_tolerance;
        crop = remove_background(crop, background_options);
    }
    const std::filesystem::path file = output_directory / extractor.filename_for(index);
    try {
        utils::save_image(file, crop);
    } catch (const utils::ImageError& error_message) {
        throw ExtractionError(fmt::format("failed to write frame {} '{}': {}", index, file.string(),
                                          error_message.what()));
    }
    result.frames.push_back({index, row, column, cell, file});
}

}  // namespace

ImageExtractor::ImageExtractor(ExtractionOptions options) : options_(std::move(options)) {}

std::filesystem::path ImageExtractor::filename_for(int index) const {
    if (index < 0) {
        throw ExtractionError(fmt::format("frame index must be non-negative, got {}", index));
    }
    return std::filesystem::path(
        fmt::format("{}_{:0{}d}{}", options_.prefix, index, options_.index_width,
                    extension_for(options_.format)));
}

ExtractionResult ImageExtractor::extract(const cv::Mat& image,
                                         const Sequence& sequence,
                                         const std::filesystem::path& output_directory) const {
    utils::validate_image(image, "source image");
    validate_options(options_);
    prepare_output_directory(output_directory);

    ExtractionResult result;
    result.frames.reserve(sequence.entries.size());
    const ImageDimensions dimensions = utils::dimensions_of(image);

    int next_index = options_.start_index;
    for (std::size_t i = 0; i < sequence.entries.size(); ++i) {
        const SequencedCell& entry = sequence.entries[i];
        const std::string label = fmt::format("cell {}", i);
        if (!can_extract(entry.cell, dimensions, label, result.warnings)) {
            continue;
        }
        write_frame(image, entry.cell, next_index++, entry.row, entry.column, output_directory,
                    *this, options_, result);
    }

    return result;
}

ExtractionResult ImageExtractor::extract_frames(
    const cv::Mat& image,
    const std::vector<FrameCrop>& frames,
    const std::filesystem::path& output_directory) const {
    utils::validate_image(image, "source image");
    validate_options(options_);
    prepare_output_directory(output_directory);

    ExtractionResult result;
    result.frames.reserve(frames.size());
    const ImageDimensions dimensions = utils::dimensions_of(image);

    for (const FrameCrop& frame : frames) {
        const std::string label = fmt::format("frame {}", frame.index);
        if (!can_extract(frame.cell, dimensions, label, result.warnings)) {
            continue;
        }
        write_frame(image, frame.cell, frame.index, frame.row, frame.column, output_directory,
                    *this, options_, result);
    }

    return result;
}

}  // namespace colex
