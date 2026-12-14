#include "colex/core/order.hpp"

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <iterator>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace colex {

namespace detail {

enum class OrderOp { source, concat, interleave, reverse };

struct OrderNode {
    OrderOp op = OrderOp::source;
    std::string source;
    std::vector<std::shared_ptr<const OrderNode>> children;
    std::size_t line = 0;
    std::size_t column = 0;
};

}  // namespace detail

namespace {

constexpr std::size_t kMaxDepth = 64;

std::string format_error(const std::string& message, std::size_t line, std::size_t column) {
    if (line == 0) {
        return message;
    }
    return fmt::format("{} at line {}, column {}", message, line, column);
}

bool is_identifier_start(char value) {
    const auto character = static_cast<unsigned char>(value);
    return std::isalpha(character) != 0 || value == '_';
}

bool is_source_identifier_start(char value) {
    const auto character = static_cast<unsigned char>(value);
    return std::isalnum(character) != 0 || value == '_';
}

bool is_identifier_char(char value) {
    const auto character = static_cast<unsigned char>(value);
    return std::isalnum(character) != 0 || value == '_' || value == '-';
}

class ExpressionParser {
public:
    explicit ExpressionParser(std::string_view text) : text_(text) {}

    std::shared_ptr<const detail::OrderNode> parse() {
        skip_trivia();
        if (at_end()) {
            fail("empty order expression");
        }
        auto root = parse_expression(0);
        skip_trivia();
        if (!at_end()) {
            fail("unexpected trailing input");
        }
        return root;
    }

private:
    [[noreturn]] void fail(const std::string& message) const {
        fail_at(message, line_, column_);
    }

    [[noreturn]] void fail_at(const std::string& message, std::size_t line,
                              std::size_t column) const {
        throw OrderExpressionError(message, line, column);
    }

    [[nodiscard]] bool at_end() const noexcept {
        return position_ >= text_.size();
    }

    [[nodiscard]] char peek() const noexcept {
        return at_end() ? '\0' : text_[position_];
    }

    char advance() {
        const char value = text_[position_++];
        if (value == '\n') {
            ++line_;
            column_ = 1;
        } else {
            ++column_;
        }
        return value;
    }

    void skip_trivia() {
        while (!at_end()) {
            const char value = peek();
            if (value == ' ' || value == '\t' || value == '\n' || value == '\r') {
                advance();
                continue;
            }
            if (value == ';') {
                while (!at_end() && peek() != '\n') {
                    advance();
                }
                continue;
            }
            break;
        }
    }

    std::string read_identifier(const std::string& expected_message,
                                bool allow_digit_start = false) {
        const bool valid_start =
            allow_digit_start ? is_source_identifier_start(peek()) : is_identifier_start(peek());
        if (at_end() || !valid_start) {
            fail(expected_message);
        }
        std::string identifier;
        while (!at_end() && is_identifier_char(peek())) {
            identifier.push_back(advance());
        }
        return identifier;
    }

    std::shared_ptr<const detail::OrderNode> parse_expression(std::size_t depth) {
        if (depth > kMaxDepth) {
            fail(fmt::format("expression nesting exceeds maximum depth of {}", kMaxDepth));
        }
        skip_trivia();
        if (at_end()) {
            fail("expected expression");
        }
        const char value = peek();
        if (value == ')') {
            fail("unexpected ')'");
        }
        if (value != '(') {
            if (!is_source_identifier_start(value)) {
                fail(fmt::format("unexpected character '{}'", value));
            }
            const std::size_t line = line_;
            const std::size_t column = column_;
            auto node = std::make_shared<detail::OrderNode>();
            node->op = detail::OrderOp::source;
            node->source = read_identifier("expected source name", true);
            node->line = line;
            node->column = column;
            return node;
        }

        const std::size_t open_line = line_;
        const std::size_t open_column = column_;
        advance();
        skip_trivia();
        if (at_end()) {
            fail_at("unterminated list: expected ')'", open_line, open_column);
        }
        if (peek() == ')') {
            fail("empty expression list");
        }

        const std::size_t operator_line = line_;
        const std::size_t operator_column = column_;
        const std::string operator_name = read_identifier("expected operator name");
        skip_trivia();

        std::vector<std::shared_ptr<const detail::OrderNode>> children;
        while (!at_end() && peek() != ')') {
            children.push_back(parse_expression(depth + 1));
            skip_trivia();
        }
        if (at_end()) {
            fail_at("unterminated list: expected ')'", open_line, open_column);
        }
        advance();

        detail::OrderOp op;
        if (operator_name == "concat") {
            op = detail::OrderOp::concat;
            if (children.empty()) {
                fail_at("operator 'concat' requires at least 1 argument", operator_line,
                        operator_column);
            }
        } else if (operator_name == "interleave") {
            op = detail::OrderOp::interleave;
            if (children.empty()) {
                fail_at("operator 'interleave' requires at least 1 argument", operator_line,
                        operator_column);
            }
        } else if (operator_name == "reverse") {
            op = detail::OrderOp::reverse;
            if (children.size() != 1) {
                fail_at(
                    fmt::format("operator 'reverse' expects 1 argument, got {}", children.size()),
                    operator_line, operator_column);
            }
        } else {
            fail_at(fmt::format("unknown operator '{}'", operator_name), operator_line,
                    operator_column);
        }

        auto node = std::make_shared<detail::OrderNode>();
        node->op = op;
        node->children = std::move(children);
        node->line = operator_line;
        node->column = operator_column;
        return node;
    }

    std::string_view text_;
    std::size_t position_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
};

std::string node_to_string(const detail::OrderNode& node) {
    if (node.op == detail::OrderOp::source) {
        return node.source;
    }
    const char* name = "";
    switch (node.op) {
        case detail::OrderOp::concat:
            name = "concat";
            break;
        case detail::OrderOp::interleave:
            name = "interleave";
            break;
        case detail::OrderOp::reverse:
            name = "reverse";
            break;
        case detail::OrderOp::source:
            break;
    }
    std::string result = "(";
    result += name;
    for (const auto& child : node.children) {
        result += ' ';
        result += node_to_string(*child);
    }
    result += ')';
    return result;
}

void collect_source_names(const detail::OrderNode& node, std::vector<std::string>& names,
                          std::set<std::string>& seen) {
    if (node.op == detail::OrderOp::source) {
        if (seen.insert(node.source).second) {
            names.push_back(node.source);
        }
        return;
    }
    for (const auto& child : node.children) {
        collect_source_names(*child, names, seen);
    }
}

std::vector<GlobalFrame> evaluate_node(
    const detail::OrderNode& node, const std::vector<NamedSequence>& sources,
    const std::unordered_map<std::string, std::size_t>& source_index) {
    switch (node.op) {
        case detail::OrderOp::source: {
            const auto found = source_index.find(node.source);
            if (found == source_index.end()) {
                throw OrderExpressionError(fmt::format("unknown source '{}'", node.source),
                                           node.line, node.column);
            }
            const std::size_t position = found->second;
            const NamedSequence& source = sources[position];
            std::vector<GlobalFrame> frames;
            frames.reserve(source.sequence.entries.size());
            for (const SequencedCell& entry : source.sequence.entries) {
                GlobalFrame frame;
                frame.source_name = source.name;
                frame.source_position = position;
                frame.source_frame = entry.index;
                frame.row = entry.row;
                frame.column = entry.column;
                frame.cell = entry.cell;
                frames.push_back(std::move(frame));
            }
            return frames;
        }
        case detail::OrderOp::concat: {
            std::vector<GlobalFrame> frames;
            for (const auto& child : node.children) {
                auto part = evaluate_node(*child, sources, source_index);
                frames.insert(frames.end(), std::make_move_iterator(part.begin()),
                              std::make_move_iterator(part.end()));
            }
            return frames;
        }
        case detail::OrderOp::interleave: {
            std::vector<std::vector<GlobalFrame>> parts;
            parts.reserve(node.children.size());
            std::size_t longest = 0;
            for (const auto& child : node.children) {
                parts.push_back(evaluate_node(*child, sources, source_index));
                longest = std::max(longest, parts.back().size());
            }
            std::vector<GlobalFrame> frames;
            for (std::size_t round = 0; round < longest; ++round) {
                for (auto& part : parts) {
                    if (round < part.size()) {
                        frames.push_back(std::move(part[round]));
                    }
                }
            }
            return frames;
        }
        case detail::OrderOp::reverse: {
            auto frames = evaluate_node(*node.children.front(), sources, source_index);
            std::reverse(frames.begin(), frames.end());
            return frames;
        }
    }
    return {};
}

}  // namespace

OrderExpressionError::OrderExpressionError(const std::string& message, std::size_t line,
                                           std::size_t column)
    : std::runtime_error(format_error(message, line, column)), line_(line), column_(column) {}

OrderExpression OrderExpression::parse(std::string_view text) {
    ExpressionParser parser(text);
    return OrderExpression(parser.parse());
}

OrderExpression::OrderExpression(std::shared_ptr<const detail::OrderNode> root)
    : root_(std::move(root)) {}

GlobalSequence OrderExpression::evaluate(const std::vector<NamedSequence>& sources) const {
    if (!root_) {
        throw OrderExpressionError("order expression is empty");
    }

    std::unordered_map<std::string, std::size_t> source_index;
    source_index.reserve(sources.size());
    for (std::size_t i = 0; i < sources.size(); ++i) {
        if (!source_index.emplace(sources[i].name, i).second) {
            throw OrderExpressionError(fmt::format("duplicate source name '{}'", sources[i].name));
        }
    }

    std::vector<GlobalFrame> frames = evaluate_node(*root_, sources, source_index);
    GlobalSequence result;
    result.frames.reserve(frames.size());
    int next_index = 1;
    for (GlobalFrame& frame : frames) {
        frame.index = next_index++;
        result.frames.push_back(std::move(frame));
    }

    const std::vector<std::string> referenced = referenced_sources();
    const std::set<std::string> used(referenced.begin(), referenced.end());
    for (const NamedSequence& source : sources) {
        if (used.find(source.name) == used.end()) {
            result.warnings.push_back(fmt::format(
                "source '{}' is declared but not used by the order expression", source.name));
        }
    }
    return result;
}

std::string OrderExpression::to_string() const {
    return root_ ? node_to_string(*root_) : std::string{};
}

std::vector<std::string> OrderExpression::referenced_sources() const {
    std::vector<std::string> names;
    if (!root_) {
        return names;
    }
    std::set<std::string> seen;
    collect_source_names(*root_, names, seen);
    return names;
}

OrderExpression default_order_expression(const std::vector<std::string>& names) {
    if (names.empty()) {
        throw std::invalid_argument("default order expression requires at least one source");
    }
    std::string text = "(concat";
    for (const std::string& name : names) {
        text += ' ';
        text += name;
    }
    text += ')';
    return OrderExpression::parse(text);
}

}  // namespace colex
