#include "colex/cli/commands.hpp"

#include "colex/core/detector.hpp"
#include "colex/core/extractor.hpp"
#include "colex/core/order.hpp"
#include "colex/core/sequence.hpp"
#include "colex/core/source.hpp"
#include "colex/utils/image.hpp"

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <exception>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace colex::cli {

int run_detect(const DetectOptions& options) {
    try {
        if (options.inputs.empty()) {
            spdlog::error("detect requires at least one input");
            return 1;
        }

        const bool multiple = options.inputs.size() > 1;
        std::filesystem::path output_directory;
        if (multiple) {
            output_directory = options.output;
            std::error_code error;
            std::filesystem::create_directories(output_directory, error);
            if (error) {
                spdlog::error("failed to create preview directory '{}': {}",
                              output_directory.string(), error.message());
                return 1;
            }
            if (!std::filesystem::is_directory(output_directory)) {
                spdlog::error("output path '{}' is not a directory", output_directory.string());
                return 1;
            }
        }

        const DetectionOptions detection_options;
        bool any_no_grid = false;
        bool any_low_confidence = false;

        for (const InputSpec& input : options.inputs) {
            const cv::Mat image = utils::load_image(input.path);
            const DetectionResult result = detect_grid(image, detection_options);
            const Sequence sequence = SequenceManager{}.sequence(result.cells);
            const std::filesystem::path preview_path =
                multiple ? output_directory / (input.name + ".png") : options.output;
            const std::string prefix =
                multiple ? fmt::format("source '{}': ", input.name) : std::string{};

            utils::save_image(preview_path, render_preview(image, result, sequence));

            spdlog::info("{}detected {}x{} grid with {} cell(s), confidence {:.2f}", prefix,
                         result.rows, result.columns, result.cell_count(), result.confidence);
            for (const std::string& warning : result.warnings) {
                spdlog::warn("{}{}", prefix, warning);
            }
            for (const std::string& warning : validate_sequence(sequence, result.image_size)) {
                spdlog::warn("{}{}", prefix, warning);
            }

            if (result.cells.empty()) {
                any_no_grid = true;
                spdlog::error("{}no grid detected; preview written to '{}'", prefix,
                              preview_path.string());
                continue;
            }
            if (result.confidence < detection_options.min_confidence) {
                any_low_confidence = true;
                spdlog::error("{}detection confidence is below threshold; inspect preview '{}'",
                              prefix, preview_path.string());
                continue;
            }
            spdlog::info("{}preview written to '{}'", prefix, preview_path.string());
        }

        if (any_no_grid) {
            return 2;
        }
        if (any_low_confidence) {
            return 3;
        }
        return 0;
    } catch (const std::exception& error) {
        spdlog::error("detect failed: {}", error.what());
        return 1;
    }
}

int run_extract(const ExtractOptions& options) {
    try {
        if (options.inputs.empty()) {
            spdlog::error("extract requires at least one input");
            return 1;
        }

        const DetectionOptions detection_options;
        const std::vector<DetectedSource> sources =
            detect_sources(options.inputs, detection_options);

        std::vector<NamedSequence> named;
        std::vector<std::string> names;
        named.reserve(sources.size());
        names.reserve(sources.size());
        for (const DetectedSource& source : sources) {
            names.push_back(source.input.name);
            named.push_back({source.input.name, source.sequence});
            spdlog::info("source '{}': {}x{} grid, {} frame(s), confidence {:.2f}",
                         source.input.name, source.detection.rows, source.detection.columns,
                         source.sequence.size(), source.detection.confidence);
            for (const std::string& warning : source.warnings) {
                spdlog::warn("source '{}': {}", source.input.name, warning);
            }
        }

        const OrderExpression expression =
            options.order_expression.empty()
                ? default_order_expression(names)
                : OrderExpression::parse(options.order_expression);
        const GlobalSequence global = expression.evaluate(named);
        for (const std::string& warning : global.warnings) {
            spdlog::warn("{}", warning);
        }
        if (global.frames.empty()) {
            spdlog::error("order expression '{}' produced no frames", expression.to_string());
            return 2;
        }
        spdlog::info("using order expression: {}", expression.to_string());

        ExtractionOptions extraction_options;
        extraction_options.format = options.format;
        extraction_options.remove_background = options.remove_background;
        extraction_options.background_tolerance = options.background_tolerance;
        const ExtractionResult result =
            extract_sources(sources, global, extraction_options, options.output);
        for (const std::string& warning : result.warnings) {
            spdlog::warn("{}", warning);
        }
        if (result.frames.empty()) {
            spdlog::error("no frames were extracted to '{}'", options.output.string());
            return 2;
        }

        spdlog::info("extracted {} frame(s) from {} source(s) to '{}'", result.frames.size(),
                     sources.size(), options.output.string());
        return 0;
    } catch (const SourceError& error) {
        spdlog::error("extract failed: {}", error.what());
        switch (error.failure()) {
            case SourceFailure::no_grid:
                return 2;
            case SourceFailure::low_confidence:
                return 3;
            case SourceFailure::load_error:
                return 1;
        }
        return 1;
    } catch (const OrderExpressionError& error) {
        spdlog::error("invalid order expression: {}", error.what());
        return 1;
    } catch (const std::exception& error) {
        spdlog::error("extract failed: {}", error.what());
        return 1;
    }
}

int run_video(const VideoOptions& options) {
    spdlog::error("'video' is not implemented yet (input: '{}', output: '{}', fps: {})",
                  options.input.string(),
                  options.output.string(),
                  options.fps);
    return 1;
}

int run_process(const ProcessOptions& options) {
    spdlog::error("'process' is not implemented yet (input: '{}', output: '{}', fps: {})",
                  options.input.string(),
                  options.output.string(),
                  options.fps);
    return 1;
}

}  // namespace colex::cli
