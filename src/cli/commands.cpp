#include "colex/cli/commands.hpp"

#include <spdlog/spdlog.h>

namespace colex::cli {

int run_detect(const DetectOptions& options) {
    spdlog::error("'detect' is not implemented yet (input: '{}', output: '{}')",
                  options.input.string(),
                  options.output.string());
    return 1;
}

int run_extract(const ExtractOptions& options) {
    spdlog::error("'extract' is not implemented yet (input: '{}', output: '{}')",
                  options.input.string(),
                  options.output.string());
    return 1;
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
