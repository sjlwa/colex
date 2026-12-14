#pragma once

#include "colex/core/detector.hpp"
#include "colex/core/extractor.hpp"
#include "colex/core/order.hpp"
#include "colex/core/types.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace colex {

struct InputSpec {
    std::string name;
    std::filesystem::path path;
};

class InputSpecError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::vector<InputSpec> parse_input_arguments(const std::vector<std::string>& raw);

struct DetectedSource {
    InputSpec input;
    ImageDimensions image_size;
    DetectionResult detection;
    Sequence sequence;
    std::vector<std::string> warnings;
};

enum class SourceFailure { load_error, no_grid, low_confidence };

class SourceError : public std::runtime_error {
public:
    SourceError(const std::string& message, SourceFailure failure)
        : std::runtime_error(message), failure_(failure) {}

    [[nodiscard]] SourceFailure failure() const noexcept {
        return failure_;
    }

private:
    SourceFailure failure_ = SourceFailure::load_error;
};

[[nodiscard]] std::vector<DetectedSource> detect_sources(
    const std::vector<InputSpec>& inputs, const DetectionOptions& options = {});

[[nodiscard]] ExtractionResult extract_sources(
    const std::vector<DetectedSource>& sources,
    const GlobalSequence& global,
    const ExtractionOptions& extraction_options,
    const std::filesystem::path& output_directory);

[[nodiscard]] std::vector<std::string> validate_global_sequence(
    const GlobalSequence& global,
    const std::vector<DetectedSource>& sources);

}  // namespace colex
