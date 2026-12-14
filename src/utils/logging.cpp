#include "colex/utils/logging.hpp"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <memory>
#include <utility>

namespace colex::utils {

void init_logging(spdlog::level::level_enum level) {
    auto sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    auto logger = std::make_shared<spdlog::logger>("colex", std::move(sink));
    logger->set_level(level);
    logger->set_pattern("[%l] %v");
    spdlog::set_default_logger(std::move(logger));
    spdlog::set_level(level);
}

}  // namespace colex::utils
