#pragma once

#include "colex/core/sequence.hpp"
#include "colex/core/types.hpp"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace colex {

struct GlobalFrame {
    int index = 0;
    std::string source_name;
    std::size_t source_position = 0;
    int source_frame = 0;
    int row = 0;
    int column = 0;
    CellRect cell;
};

struct GlobalSequence {
    std::vector<GlobalFrame> frames;
    std::vector<std::string> warnings;
};

struct NamedSequence {
    std::string name;
    Sequence sequence;
};

class OrderExpressionError : public std::runtime_error {
public:
    explicit OrderExpressionError(const std::string& message, std::size_t line = 0,
                                  std::size_t column = 0);

    [[nodiscard]] std::size_t line() const noexcept {
        return line_;
    }

    [[nodiscard]] std::size_t column() const noexcept {
        return column_;
    }

private:
    std::size_t line_ = 0;
    std::size_t column_ = 0;
};

namespace detail {
struct OrderNode;
}

class OrderExpression {
public:
    [[nodiscard]] static OrderExpression parse(std::string_view text);

    [[nodiscard]] GlobalSequence evaluate(const std::vector<NamedSequence>& sources) const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::vector<std::string> referenced_sources() const;

private:
    explicit OrderExpression(std::shared_ptr<const detail::OrderNode> root);

    std::shared_ptr<const detail::OrderNode> root_;
};

[[nodiscard]] OrderExpression default_order_expression(const std::vector<std::string>& names);

}  // namespace colex
