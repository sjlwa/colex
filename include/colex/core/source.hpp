#pragma once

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

}  // namespace colex
