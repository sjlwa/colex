#include "colex/cli/arguments.hpp"

#include "colex/cli/commands.hpp"

#include <CLI/CLI.hpp>
#include <spdlog/spdlog.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#ifndef COLEX_VERSION
#define COLEX_VERSION "dev"
#endif

namespace colex::cli {
namespace {

bool prepare_inputs(const std::vector<std::string>& raw, std::vector<InputSpec>& inputs) {
    try {
        inputs = parse_input_arguments(raw);
    } catch (const InputSpecError& error) {
        spdlog::error("invalid --input: {}", error.what());
        return false;
    }

    for (const InputSpec& input : inputs) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(input.path, error)) {
            spdlog::error("source '{}': input '{}' is not a readable regular file", input.name,
                          input.path.string());
            return false;
        }
    }
    return true;
}

}  // namespace

int run(int argc, char** argv) {
    CLI::App app{"C++ image grid extractor and video generator", "colex"};
    app.set_version_flag("--version", COLEX_VERSION, "Show version and exit");
    app.require_subcommand(1);
    app.fallthrough(true);

    bool verbose = false;
    app.add_flag("-v,--verbose", verbose, "Enable debug logging");

    std::vector<std::string> detect_raw_inputs;
    DetectOptions detect_options;
    auto* detect = app.add_subcommand("detect", "Detect the grid and write a preview image");
    detect
        ->add_option("--input", detect_raw_inputs,
                     "Input collage image(s); one --input accepts multiple values "
                     "(name=path optional; bare files are named by position)")
        ->required()
        ->expected(-1);
    detect->add_option("--output", detect_options.output,
                       "Preview image path, or directory when using multiple inputs")
        ->required();

    std::vector<std::string> extract_raw_inputs;
    ExtractOptions extract_options;
    std::string extract_format = "webp";
    auto* extract = app.add_subcommand("extract", "Detect the grid and extract every cell");
    extract
        ->add_option("--input", extract_raw_inputs,
                     "Input collage image(s); one --input accepts multiple values "
                     "(name=path optional; bare files are named by position)")
        ->required()
        ->expected(-1);
    extract->add_option("--output", extract_options.output, "Output directory for extracted frames")
        ->required();
    extract->add_option("--format", extract_format,
                        "Output frame format: webp (lossless, default) or png")
        ->default_val("webp")
        ->check(CLI::IsMember({"webp", "png"}));
    extract->add_flag("--remove-background", extract_options.remove_background,
                      "Make border-connected background transparent (WebP/PNG)");
    extract->add_option("--background-tolerance", extract_options.background_tolerance,
                        "Background color tolerance (0-255)")
        ->default_val(12)
        ->check(CLI::Range(0, 255));
    extract->add_option("--order-expr", extract_options.order_expression,
                        "S-expression frame order, e.g. '(concat (interleave a b) c)'");

    VideoOptions video_options;
    auto* video = app.add_subcommand("video", "Generate a video from an existing frame sequence");
    video->add_option("--input", video_options.input, "Directory containing frames")
        ->required()
        ->check(CLI::ExistingDirectory);
    video->add_option("--output", video_options.output, "Output video file")->required();
    video->add_option("--fps", video_options.fps, "Frames per second")
        ->default_val(12)
        ->check(CLI::PositiveNumber);

    ProcessOptions process_options;
    auto* process = app.add_subcommand("process", "Run the complete workflow");
    process->add_option("--input", process_options.input, "Input collage image")
        ->required()
        ->check(CLI::ExistingFile);
    process->add_option("--output", process_options.output, "Output directory")->required();
    process->add_option("--fps", process_options.fps, "Frames per second")
        ->default_val(12)
        ->check(CLI::PositiveNumber);

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& error) {
        return app.exit(error);
    }

    if (verbose) {
        spdlog::set_level(spdlog::level::debug);
    }

    if (app.got_subcommand(detect)) {
        if (!prepare_inputs(detect_raw_inputs, detect_options.inputs)) {
            return 1;
        }
        return run_detect(detect_options);
    }
    if (app.got_subcommand(extract)) {
        extract_options.format =
            extract_format == "png" ? FrameFormat::png : FrameFormat::webp;
        if (!prepare_inputs(extract_raw_inputs, extract_options.inputs)) {
            return 1;
        }
        return run_extract(extract_options);
    }
    if (app.got_subcommand(video)) {
        return run_video(video_options);
    }
    if (app.got_subcommand(process)) {
        return run_process(process_options);
    }
    return 0;
}

}  // namespace colex::cli
