#include "colex/core/types.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("CellRect geometry helpers", "[types]") {
    const colex::CellRect rect{10, 20, 30, 40};

    REQUIRE(rect.right() == 40);
    REQUIRE(rect.bottom() == 60);
    REQUIRE(rect.area() == 1200);
    REQUIRE_FALSE(rect.empty());
    REQUIRE(rect.contains(10, 20));
    REQUIRE(rect.contains(39, 59));
    REQUIRE_FALSE(rect.contains(40, 20));
    REQUIRE_FALSE(rect.contains(10, 60));

    REQUIRE(rect.intersects({39, 59, 5, 5}));
    REQUIRE_FALSE(rect.intersects({40, 60, 5, 5}));

    const colex::CellRect expected{20, 30, 20, 30};
    REQUIRE(rect.intersection({20, 30, 30, 30}) == expected);
    REQUIRE(rect.intersection({100, 100, 5, 5}).empty());

    REQUIRE(colex::CellRect{}.empty());
    REQUIRE((colex::CellRect{0, 0, 0, 10}.area() == 0));
}

TEST_CASE("ImageDimensions reports emptiness and pixel count", "[types]") {
    REQUIRE(colex::ImageDimensions{}.empty());
    REQUIRE(colex::ImageDimensions{}.pixel_count() == 0);
    REQUIRE((colex::ImageDimensions{4, 5}.pixel_count() == 20));
    REQUIRE_FALSE((colex::ImageDimensions{4, 5}.empty()));
}

TEST_CASE("DetectionResult reports grid state", "[types]") {
    colex::DetectionResult result;
    REQUIRE_FALSE(result.has_grid());
    REQUIRE(result.cell_count() == 0);

    result.cells.push_back({0, 0, 10, 10});
    result.cells.push_back({10, 0, 10, 10});
    result.rows = 1;
    result.columns = 2;
    result.confidence = 0.9;
    result.image_size = {20, 10};

    REQUIRE(result.has_grid());
    REQUIRE(result.cell_count() == 2);
    REQUIRE(result.image_size.pixel_count() == 200);
}
