#include "colex/core/source.hpp"

#include <fmt/format.h>

#include <cctype>
#include <filesystem>
#include <set>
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

}  // namespace colex
