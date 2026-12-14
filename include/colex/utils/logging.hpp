#pragma once

#include <spdlog/common.h>

namespace colex::utils {

void init_logging(spdlog::level::level_enum level = spdlog::level::info);

}  // namespace colex::utils
