#include "colex/core/order.hpp"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

colex::Sequence make_sequence(int count) {
    colex::Sequence sequence;
    sequence.rows = 1;
    sequence.columns = count;
    for (int i = 0; i < count; ++i) {
        sequence.entries.push_back({{i * 10, 0, 10, 10}, 0, i, i + 1});
    }
    return sequence;
}

std::vector<colex::NamedSequence> make_sources() {
    return {
        {"a", make_sequence(2)},
        {"b", make_sequence(3)},
    };
}

std::string describe(const colex::GlobalSequence& sequence) {
    std::string result;
    for (const colex::GlobalFrame& frame : sequence.frames) {
        if (!result.empty()) {
            result += ' ';
        }
        result += frame.source_name;
        result += ':';
        result += std::to_string(frame.source_frame);
    }
    return result;
}

}  // namespace

TEST_CASE("order expression parses and renders canonical form", "[order]") {
    const colex::OrderExpression expression = colex::OrderExpression::parse(
        "  ( concat (interleave a b) ; comment\n (reverse c) ) ");
    REQUIRE(expression.to_string() == "(concat (interleave a b) (reverse c))");
    REQUIRE(expression.referenced_sources() == std::vector<std::string>{"a", "b", "c"});

    const colex::OrderExpression bare = colex::OrderExpression::parse("alpha_1-b");
    REQUIRE(bare.to_string() == "alpha_1-b");
    REQUIRE(bare.referenced_sources() == std::vector<std::string>{"alpha_1-b"});
}

TEST_CASE("default order expression concatenates sources", "[order]") {
    REQUIRE(colex::default_order_expression({"s1", "s2", "s3"}).to_string() ==
            "(concat s1 s2 s3)");
    REQUIRE(colex::default_order_expression({"1", "2", "3"}).to_string() ==
            "(concat 1 2 3)");
    REQUIRE(colex::default_order_expression({"a"}).to_string() == "(concat a)");
    REQUIRE_THROWS_AS(colex::default_order_expression({}), std::invalid_argument);
}

TEST_CASE("order expression evaluates bare source and concat", "[order]") {
    const auto sources = make_sources();
    const colex::OrderExpression expression = colex::OrderExpression::parse("(concat a b)");
    const colex::GlobalSequence global = expression.evaluate(sources);

    REQUIRE(describe(global) == "a:1 a:2 b:1 b:2 b:3");
    REQUIRE(global.warnings.empty());
    for (std::size_t i = 0; i < global.frames.size(); ++i) {
        REQUIRE(global.frames[i].index == static_cast<int>(i) + 1);
    }

    REQUIRE(global.frames[0].source_name == "a");
    REQUIRE(global.frames[0].source_position == 0);
    REQUIRE(global.frames[0].source_frame == 1);
    REQUIRE(global.frames[0].row == 0);
    REQUIRE(global.frames[0].column == 0);
    REQUIRE(global.frames[0].cell == sources[0].sequence.entries[0].cell);

    REQUIRE(global.frames[2].source_name == "b");
    REQUIRE(global.frames[2].source_position == 1);
    REQUIRE(global.frames[2].source_frame == 1);
    REQUIRE(global.frames[2].cell == sources[1].sequence.entries[0].cell);

    const colex::GlobalSequence bare = colex::OrderExpression::parse("b").evaluate(sources);
    REQUIRE(describe(bare) == "b:1 b:2 b:3");
}

TEST_CASE("interleave round-robins and skips exhausted sources", "[order]") {
    const std::vector<colex::NamedSequence> sources = {
        {"a", make_sequence(2)},
        {"b", make_sequence(3)},
        {"c", make_sequence(1)},
    };
    const colex::GlobalSequence global =
        colex::OrderExpression::parse("(interleave a b c)").evaluate(sources);

    REQUIRE(describe(global) == "a:1 b:1 c:1 a:2 b:2 b:3");
    for (std::size_t i = 0; i < global.frames.size(); ++i) {
        REQUIRE(global.frames[i].index == static_cast<int>(i) + 1);
    }
}

TEST_CASE("order expression accepts numeric source names", "[order]") {
    const std::vector<colex::NamedSequence> sources = {
        {"1", make_sequence(2)},
        {"2", make_sequence(1)},
        {"3", make_sequence(2)},
        {"4", make_sequence(1)},
    };
    const colex::OrderExpression expression =
        colex::OrderExpression::parse("(concat 1 2 (interleave 3 4))");
    REQUIRE(expression.referenced_sources() ==
            std::vector<std::string>{"1", "2", "3", "4"});

    const colex::GlobalSequence global = expression.evaluate(sources);
    REQUIRE(describe(global) == "1:1 1:2 2:1 3:1 4:1 3:2");
}

TEST_CASE("order expression reverses sources and subexpressions", "[order]") {
    const auto sources = make_sources();

    REQUIRE(describe(colex::OrderExpression::parse("(reverse a)").evaluate(sources)) == "a:2 a:1");

    const colex::GlobalSequence reversed =
        colex::OrderExpression::parse("(reverse (interleave a b))").evaluate(sources);
    REQUIRE(describe(reversed) == "b:3 b:2 a:2 b:1 a:1");

    const std::vector<colex::NamedSequence> equal_sources = {
        {"a", make_sequence(2)},
        {"b", make_sequence(2)},
        {"c", make_sequence(2)},
    };
    const colex::GlobalSequence nested =
        colex::OrderExpression::parse("(concat (interleave a b) (reverse c))")
            .evaluate(equal_sources);
    REQUIRE(describe(nested) == "a:1 b:1 a:2 b:2 c:2 c:1");
}

TEST_CASE("interleave tolerates empty sources and repeated references", "[order]") {
    const std::vector<colex::NamedSequence> sources = {
        {"empty", make_sequence(0)},
        {"a", make_sequence(2)},
    };

    REQUIRE(describe(colex::OrderExpression::parse("(interleave empty a)").evaluate(sources)) ==
            "a:1 a:2");
    REQUIRE(describe(colex::OrderExpression::parse("(interleave a a)").evaluate(sources)) ==
            "a:1 a:1 a:2 a:2");
}

TEST_CASE("unused sources produce warnings", "[order]") {
    const std::vector<colex::NamedSequence> sources = {
        {"a", make_sequence(1)},
        {"b", make_sequence(1)},
        {"c", make_sequence(1)},
    };
    const colex::OrderExpression expression = colex::OrderExpression::parse("(concat a c)");
    REQUIRE(expression.referenced_sources() == std::vector<std::string>{"a", "c"});

    const colex::GlobalSequence global = expression.evaluate(sources);
    REQUIRE(describe(global) == "a:1 c:1");
    REQUIRE(global.warnings.size() == 1);
    REQUIRE(global.warnings.front().find("'b'") != std::string::npos);
}

TEST_CASE("order expression reports syntax errors with positions", "[order]") {
    const auto require_error = [](std::string_view text, std::string_view message,
                                  std::size_t line, std::size_t column) {
        try {
            (void)colex::OrderExpression::parse(text);
            FAIL("expected parse error");
        } catch (const colex::OrderExpressionError& error) {
            REQUIRE(std::string(error.what()).find(message) != std::string::npos);
            REQUIRE(error.line() == line);
            REQUIRE(error.column() == column);
        }
    };

    require_error("", "empty order expression", 1, 1);
    require_error(")", "unexpected ')'", 1, 1);
    require_error("$", "unexpected character '$'", 1, 1);
    require_error("()", "empty expression list", 1, 2);
    require_error("(bogus a)", "unknown operator 'bogus'", 1, 2);
    require_error("(reverse a b)", "operator 'reverse' expects 1 argument, got 2", 1, 2);
    require_error("(concat)", "operator 'concat' requires at least 1 argument", 1, 2);
    require_error("(concat a", "unterminated list", 1, 1);
    require_error("a b", "unexpected trailing input", 1, 3);
    require_error("(concat\n  a\n  $)", "unexpected character '$'", 3, 3);
}

TEST_CASE("order expression rejects excessive nesting", "[order]") {
    std::string text;
    for (int i = 0; i < 80; ++i) {
        text += "(reverse ";
    }
    text += "a";
    for (int i = 0; i < 80; ++i) {
        text += ")";
    }

    try {
        (void)colex::OrderExpression::parse(text);
        FAIL("expected nesting error");
    } catch (const colex::OrderExpressionError& error) {
        REQUIRE(std::string(error.what()).find("nesting exceeds") != std::string::npos);
    }
}

TEST_CASE("order expression rejects unknown and duplicate sources", "[order]") {
    const auto sources = make_sources();
    try {
        (void)colex::OrderExpression::parse("(concat a missing)").evaluate(sources);
        FAIL("expected unknown source error");
    } catch (const colex::OrderExpressionError& error) {
        REQUIRE(std::string(error.what()).find("unknown source 'missing'") != std::string::npos);
        REQUIRE(error.line() == 1);
        REQUIRE(error.column() == 11);
    }

    const std::vector<colex::NamedSequence> duplicates = {
        {"a", make_sequence(1)},
        {"a", make_sequence(1)},
    };
    REQUIRE_THROWS_AS(colex::OrderExpression::parse("a").evaluate(duplicates),
                      colex::OrderExpressionError);
}
