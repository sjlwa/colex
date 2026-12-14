#include "colex/core/source.hpp"

#include "colex/utils/image.hpp"

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace colex {
namespace {

bool is_identifier_start(char value) {
    const auto character = static_cast<unsigned char>(value);
    return std::isalpha(character) != 0 || value == '_';
}

bool is_identifier_char(char value) {
    const auto character = static_cast<unsigned char>(value);
    return std::isalnum(character) != 0 || value == '_' || value == '-';
}

bool is_valid_identifier(const std::string& value) {
    if (value.empty() || !is_identifier_start(value.front())) {
        return false;
    }
    for (const char character : value) {
        if (!is_identifier_char(character)) {
            return false;
        }
    }
    return true;
}

}  // namespace

std::vector<InputSpec> parse_input_arguments(const std::vector<std::string>& raw) {
    std::vector<InputSpec> result;
    result.reserve(raw.size());
    std::set<std::string> used_names;

    for (std::size_t index = 0; index < raw.size(); ++index) {
        const std::string& value = raw[index];
        if (value.empty()) {
            throw InputSpecError(fmt::format("input {}: value must not be empty", index + 1));
        }

        std::string name;
        std::string path_text = value;
        const std::size_t separator = value.find('=');
        if (separator != std::string::npos && separator > 0) {
            const std::string prefix = value.substr(0, separator);
            const std::string suffix = value.substr(separator + 1);
            if (is_valid_identifier(prefix)) {
                if (suffix.empty()) {
                    throw InputSpecError(fmt::format("input {}: path must not be empty", index + 1));
                }
                name = prefix;
                path_text = suffix;
            }
        }

        if (!name.empty()) {
            if (!used_names.insert(name).second) {
                throw InputSpecError(
                    fmt::format("input {}: duplicate input name '{}'", index + 1, name));
            }
        } else {
            std::size_t number = index + 1;
            do {
                name = fmt::format("s{}", number++);
            } while (used_names.contains(name));
            used_names.insert(name);
        }

        result.push_back({std::move(name), std::filesystem::path(path_text)});
    }

    return result;
}

namespace {

std::string source_label(const InputSpec& input) {
    return fmt::format("source '{}' ({})", input.name, input.path.string());
}

}  // namespace

std::vector<DetectedSource> detect_sources(const std::vector<InputSpec>& inputs,
                                           const DetectionOptions& options) {
    std::vector<DetectedSource> result;
    result.reserve(inputs.size());

    for (const InputSpec& input : inputs) {
        cv::Mat image;
        try {
            image = utils::load_image(input.path);
        } catch (const std::exception& error) {
            throw SourceError(fmt::format("{}: {}", source_label(input), error.what()),
                              SourceFailure::load_error);
        }

        DetectedSource source;
        source.input = input;
        source.detection = detect_grid(image, options);
        source.image_size = source.detection.image_size;
        if (source.image_size.empty()) {
            source.image_size = utils::dimensions_of(image);
        }
        source.sequence = SequenceManager{}.sequence(source.detection.cells);
        source.warnings = source.detection.warnings;
        const std::vector<std::string> sequence_warnings =
            validate_sequence(source.sequence, source.image_size);
        source.warnings.insert(source.warnings.end(), sequence_warnings.begin(),
                               sequence_warnings.end());

        if (source.detection.cells.empty()) {
            throw SourceError(fmt::format("{}: no grid detected", source_label(input)),
                              SourceFailure::no_grid);
        }
        if (source.detection.confidence < options.min_confidence) {
            throw SourceError(fmt::format(
                                  "{}: detection confidence {:.2f} is below threshold {:.2f}",
                                  source_label(input), source.detection.confidence,
                                  options.min_confidence),
                              SourceFailure::low_confidence);
        }
        result.push_back(std::move(source));
    }

    return result;
}

std::vector<std::string> validate_global_sequence(const GlobalSequence& global,
                                                  const std::vector<DetectedSource>& sources) {
    std::vector<std::string> warnings;
    if (global.frames.empty()) {
        warnings.emplace_back("global sequence is empty");
        return warnings;
    }

    for (std::size_t i = 0; i < global.frames.size(); ++i) {
        const GlobalFrame& frame = global.frames[i];
        if (frame.index != static_cast<int>(i) + 1) {
            warnings.push_back(
                fmt::format("frame {} has non-contiguous index {}", i, frame.index));
        }
        if (frame.source_position >= sources.size()) {
            warnings.push_back(fmt::format("frame index {} references missing source position {}",
                                           frame.index, frame.source_position));
            continue;
        }

        const DetectedSource& source = sources[frame.source_position];
        if (frame.source_name != source.input.name) {
            warnings.push_back(fmt::format(
                "frame index {} names source '{}' but source position {} is '{}'", frame.index,
                frame.source_name, frame.source_position, source.input.name));
        }
        if (frame.source_frame < 1) {
            warnings.push_back(fmt::format("frame index {} has invalid source frame {}",
                                           frame.index, frame.source_frame));
        } else {
            const auto found = std::find_if(
                source.sequence.entries.begin(), source.sequence.entries.end(),
                [&frame](const SequencedCell& entry) {
                    return entry.index == frame.source_frame;
                });
            if (found == source.sequence.entries.end()) {
                warnings.push_back(fmt::format(
                    "frame index {} references missing source frame {}", frame.index,
                    frame.source_frame));
            }
        }

        if (frame.cell.empty()) {
            warnings.push_back(
                fmt::format("frame index {} has invalid cell dimensions", frame.index));
        } else if (frame.cell.x < 0 || frame.cell.y < 0 ||
                   frame.cell.right() > source.image_size.width ||
                   frame.cell.bottom() > source.image_size.height) {
            warnings.push_back(fmt::format(
                "frame index {} cell ({}, {}, {}x{}) exceeds source '{}' bounds {}x{}", frame.index,
                frame.cell.x, frame.cell.y, frame.cell.width, frame.cell.height, source.input.name,
                source.image_size.width, source.image_size.height));
        }

        if (frame.row < 0 || frame.column < 0) {
            warnings.push_back(
                fmt::format("frame index {} has a negative grid position", frame.index));
        }
        if (source.sequence.rows > 0 && frame.row >= source.sequence.rows) {
            warnings.push_back(fmt::format("frame index {} row {} is outside source grid rows {}",
                                           frame.index, frame.row, source.sequence.rows));
        }
        if (source.sequence.columns > 0 && frame.column >= source.sequence.columns) {
            warnings.push_back(fmt::format(
                "frame index {} column {} is outside source grid columns {}", frame.index,
                frame.column, source.sequence.columns));
        }
    }

    return warnings;
}

ExtractionResult extract_sources(const std::vector<DetectedSource>& sources,
                                 const GlobalSequence& global,
                                 const ExtractionOptions& extraction_options,
                                 const std::filesystem::path& output_directory) {
    if (global.frames.empty()) {
        throw ExtractionError("no frames to extract");
    }

    std::vector<std::vector<const GlobalFrame*>> grouped(sources.size());
    for (const GlobalFrame& frame : global.frames) {
        if (frame.index < 1) {
            throw ExtractionError(fmt::format("frame has invalid index {}", frame.index));
        }
        if (frame.source_position >= sources.size()) {
            throw ExtractionError(fmt::format("frame {} references missing source position {}",
                                              frame.index, frame.source_position));
        }
        grouped[frame.source_position].push_back(&frame);
    }

    const ImageExtractor extractor(extraction_options);
    ExtractionResult result;

    for (std::size_t position = 0; position < sources.size(); ++position) {
        if (grouped[position].empty()) {
            continue;
        }
        const DetectedSource& source = sources[position];

        cv::Mat image;
        try {
            image = utils::load_image(source.input.path);
        } catch (const std::exception& error) {
            throw ExtractionError(fmt::format("{}: {}", source_label(source.input), error.what()));
        }

        std::vector<FrameCrop> crops;
        crops.reserve(grouped[position].size());
        for (const GlobalFrame* frame : grouped[position]) {
            if (frame->source_name != source.input.name) {
                throw ExtractionError(fmt::format(
                    "frame {} names source '{}' but source position {} is '{}'", frame->index,
                    frame->source_name, position, source.input.name));
            }
            const int output_index = extraction_options.start_index + frame->index - 1;
            crops.push_back({output_index, frame->row, frame->column, frame->cell});
        }

        ExtractionResult source_result = extractor.extract_frames(image, crops, output_directory);
        result.frames.insert(result.frames.end(),
                             std::make_move_iterator(source_result.frames.begin()),
                             std::make_move_iterator(source_result.frames.end()));
        result.warnings.insert(result.warnings.end(),
                               std::make_move_iterator(source_result.warnings.begin()),
                               std::make_move_iterator(source_result.warnings.end()));
    }

    std::sort(result.frames.begin(), result.frames.end(),
              [](const ExtractedFrame& left, const ExtractedFrame& right) {
                  return left.index < right.index;
              });

    const std::vector<std::string> global_warnings = validate_global_sequence(global, sources);
    result.warnings.insert(result.warnings.end(), global_warnings.begin(), global_warnings.end());

    if (result.frames.size() != global.frames.size()) {
        throw ExtractionError(fmt::format("expected {} frame(s) but extracted {}", global.frames.size(),
                                          result.frames.size()));
    }
    for (std::size_t i = 1; i < result.frames.size(); ++i) {
        if (result.frames[i - 1].index == result.frames[i].index) {
            throw ExtractionError(
                fmt::format("duplicate output frame index {}", result.frames[i].index));
        }
    }

    return result;
}

}  // namespace colex
