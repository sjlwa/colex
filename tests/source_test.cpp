#include "colex/core/source.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace {

void require_error(const std::vector<std::string>& raw, std::string_view message) {
    try {
        (void)colex::parse_input_arguments(raw);
        FAIL("expected input spec error");
    } catch (const colex::InputSpecError& error) {
        REQUIRE(std::string(error.what()).find(message) != std::string::npos);
    }
}

}  // namespace

TEST_CASE("parse_input_arguments parses named and bare inputs", "[source]") {
    const auto inputs =
        colex::parse_input_arguments({"a=first.png", "second.png", "c=third.png"});

    REQUIRE(inputs.size() == 3);
    REQUIRE(inputs[0].name == "a");
    REQUIRE(inputs[0].path.string() == "first.png");
    REQUIRE(inputs[1].name == "s2");
    REQUIRE(inputs[1].path.string() == "second.png");
    REQUIRE(inputs[2].name == "c");
    REQUIRE(inputs[2].path.string() == "third.png");
}

TEST_CASE("parse_input_arguments auto-names bare inputs and skips used names", "[source]") {
    const auto bare = colex::parse_input_arguments({"first.png", "second.png"});
    REQUIRE(bare.size() == 2);
    REQUIRE(bare[0].name == "s1");
    REQUIRE(bare[1].name == "s2");

    const auto explicit_first = colex::parse_input_arguments({"s1=one.png", "bare.png"});
    REQUIRE(explicit_first.size() == 2);
    REQUIRE(explicit_first[0].name == "s1");
    REQUIRE(explicit_first[1].name == "s2");

    const auto collision = colex::parse_input_arguments({"s2=one.png", "bare.png"});
    REQUIRE(collision.size() == 2);
    REQUIRE(collision[0].name == "s2");
    REQUIRE(collision[1].name == "s3");
}

TEST_CASE("parse_input_arguments accepts identifiers with underscores and hyphens", "[source]") {
    const auto inputs = colex::parse_input_arguments({"left_top-1=first.png"});
    REQUIRE(inputs.size() == 1);
    REQUIRE(inputs[0].name == "left_top-1");
    REQUIRE(inputs[0].path.string() == "first.png");
}

TEST_CASE("parse_input_arguments falls back to paths containing equals", "[source]") {
    const auto relative = colex::parse_input_arguments({"./a=b.png"});
    REQUIRE(relative.size() == 1);
    REQUIRE(relative[0].name == "s1");
    REQUIRE(relative[0].path.string() == "./a=b.png");

    const auto digit_prefix = colex::parse_input_arguments({"1a=x.png"});
    REQUIRE(digit_prefix.size() == 1);
    REQUIRE(digit_prefix[0].name == "s1");
    REQUIRE(digit_prefix[0].path.string() == "1a=x.png");
}

TEST_CASE("parse_input_arguments rejects empty, empty-path, and duplicate inputs", "[source]") {
    require_error({""}, "value must not be empty");
    require_error({"a="}, "path must not be empty");
    require_error({"a=one.png", "a=two.png"}, "duplicate input name 'a'");
    require_error({"bare.png", "s1=one.png"}, "duplicate input name 's1'");
}

TEST_CASE("parse_input_arguments accepts an empty input list", "[source]") {
    REQUIRE(colex::parse_input_arguments({}).empty());
}
