#include "colex/cli/arguments.hpp"

#include "colex/cli/commands.hpp"

#include <CLI/CLI.hpp>
#include <spdlog/spdlog.h>

#ifndef COLEX_VERSION
#define COLEX_VERSION "dev"
#endif

namespace colex::cli {

int run(int argc, char** argv) {
    CLI::App app{"C++ image grid extractor and video generator", "colex"};
    app.set_version_flag("--version", COLEX_VERSION, "Show version and exit");
    app.require_subcommand(1);
    app.fallthrough(true);

    bool verbose = false;
    app.add_flag("-v,--verbose", verbose, "Enable debug logging");

    DetectOptions detect_options;
    auto* detect = app.add_subcommand("detect", "Detect the grid and write a preview image");
    detect->add_option("--input", detect_options.input, "Input collage image")
        ->required()
        ->check(CLI::ExistingFile);
    detect->add_option("--output", detect_options.output, "Preview image output path")->required();

    ExtractOptions extract_options;
    auto* extract = app.add_subcommand("extract", "Detect the grid and extract every cell");
    extract->add_option("--input", extract_options.input, "Input collage image")
        ->required()
        ->check(CLI::ExistingFile);
    extract->add_option("--output", extract_options.output, "Output directory for extracted frames")
        ->required();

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
        return run_detect(detect_options);
    }
    if (app.got_subcommand(extract)) {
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
