#include "colex/cli/commands.hpp"

#include "colex/core/detector.hpp"
#include "colex/core/extractor.hpp"
#include "colex/core/sequence.hpp"
#include "colex/utils/image.hpp"

#include <spdlog/spdlog.h>

#include <exception>

namespace colex::cli {

int run_detect(const DetectOptions& options) {
    try {
        const cv::Mat image = utils::load_image(options.input);
        const DetectionOptions detection_options;
        const DetectionResult result = detect_grid(image, detection_options);
        const Sequence sequence = SequenceManager{}.sequence(result.cells);

        utils::save_image(options.output, render_preview(image, result, sequence));

        spdlog::info("detected {}x{} grid with {} cell(s), confidence {:.2f}", result.rows,
                     result.columns, result.cell_count(), result.confidence);
        for (const auto& warning : result.warnings) {
            spdlog::warn("{}", warning);
        }
        for (const auto& warning : validate_sequence(sequence, result.image_size)) {
            spdlog::warn("{}", warning);
        }

        if (result.cells.empty()) {
            spdlog::error("no grid detected; preview written to '{}'", options.output.string());
            return 2;
        }
        if (result.confidence < detection_options.min_confidence) {
            spdlog::error("detection confidence is below threshold; inspect preview '{}'",
                          options.output.string());
            return 3;
        }
        spdlog::info("preview written to '{}'", options.output.string());
        return 0;
    } catch (const std::exception& error) {
        spdlog::error("detect failed: {}", error.what());
        return 1;
    }
}

int run_extract(const ExtractOptions& options) {
    try {
        const cv::Mat image = utils::load_image(options.input);
        const DetectionOptions detection_options;
        const DetectionResult detection = detect_grid(image, detection_options);
        const Sequence sequence = SequenceManager{}.sequence(detection.cells);

        for (const auto& warning : detection.warnings) {
            spdlog::warn("{}", warning);
        }
        for (const auto& warning : validate_sequence(sequence, detection.image_size)) {
            spdlog::warn("{}", warning);
        }

        if (detection.cells.empty()) {
            spdlog::error("no grid detected in '{}'; run 'detect' to inspect a preview",
                          options.input.string());
            return 2;
        }
        if (detection.confidence < detection_options.min_confidence) {
            spdlog::error("detection confidence {:.2f} is below threshold {:.2f}; refusing to "
                          "extract (run 'detect' to inspect a preview)",
                          detection.confidence, detection_options.min_confidence);
            return 3;
        }

        const ExtractionResult result =
            ImageExtractor{}.extract(image, sequence, options.output);
        for (const auto& warning : result.warnings) {
            spdlog::warn("{}", warning);
        }

        if (result.frames.empty()) {
            spdlog::error("no frames were extracted to '{}'", options.output.string());
            return 2;
        }

        spdlog::info("extracted {} frame(s) to '{}' ({}x{} grid, confidence {:.2f})",
                     result.frames.size(), options.output.string(), detection.rows,
                     detection.columns, detection.confidence);
        return 0;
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
