#include "colex/core/extractor.hpp"

#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <opencv2/core.hpp>

#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace colex {

ImageExtractor::ImageExtractor(ExtractionOptions options) : options_(std::move(options)) {}

std::filesystem::path ImageExtractor::filename_for(int index) const {
    if (index < 0) {
        throw ExtractionError(fmt::format("frame index must be non-negative, got {}", index));
    }
    return std::filesystem::path(
        fmt::format("{}_{:0{}d}{}", options_.prefix, index, options_.index_width,
                    options_.extension));
}

ExtractionResult ImageExtractor::extract(const cv::Mat& image,
                                         const Sequence& sequence,
                                         const std::filesystem::path& output_directory) const {
    utils::validate_image(image, "source image");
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

    ExtractionResult result;
    result.frames.reserve(sequence.entries.size());
    const ImageDimensions dimensions = utils::dimensions_of(image);

    int next_index = options_.start_index;
    for (std::size_t i = 0; i < sequence.entries.size(); ++i) {
        const SequencedCell& entry = sequence.entries[i];
        const CellRect& cell = entry.cell;
        if (cell.empty()) {
            result.warnings.push_back(
                fmt::format("skipping cell {} with invalid dimensions", i));
            continue;
        }
        if (cell.x < 0 || cell.y < 0 || cell.right() > dimensions.width ||
            cell.bottom() > dimensions.height) {
            result.warnings.push_back(fmt::format(
                "skipping cell {}: rectangle ({}, {}, {}x{}) exceeds image bounds {}x{}", i, cell.x,
                cell.y, cell.width, cell.height, dimensions.width, dimensions.height));
            continue;
        }

        const cv::Mat crop = image(cv::Rect(cell.x, cell.y, cell.width, cell.height)).clone();
        const int index = next_index++;
        const std::filesystem::path file = output_directory / filename_for(index);
        try {
            utils::save_image(file, crop);
        } catch (const utils::ImageError& error_message) {
            throw ExtractionError(fmt::format("failed to write frame {} '{}': {}", index,
                                              file.string(), error_message.what()));
        }
        result.frames.push_back({index, entry.row, entry.column, cell, file});
    }

    return result;
}

}  // namespace colex
