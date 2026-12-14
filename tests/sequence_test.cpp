#include "colex/core/sequence.hpp"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

class ReverseStrategy final : public colex::OrderingStrategy {
public:
    [[nodiscard]] std::string_view name() const noexcept override {
        return "reverse";
    }

    [[nodiscard]] colex::Sequence order(const std::vector<colex::CellRect>& cells) const override {
        colex::Sequence sequence;
        sequence.rows = cells.empty() ? 0 : 1;
        for (auto it = cells.rbegin(); it != cells.rend(); ++it) {
            sequence.entries.push_back(
                {*it, 0, static_cast<int>(sequence.entries.size()),
                 static_cast<int>(sequence.entries.size()) + 1});
        }
        sequence.columns = static_cast<int>(sequence.entries.size());
        return sequence;
    }
};

void require_xy(const colex::SequencedCell& entry, int x, int y) {
    REQUIRE(entry.cell.x == x);
    REQUIRE(entry.cell.y == y);
}

}  // namespace

TEST_CASE("reading order sorts cells left to right, top to bottom", "[sequence]") {
    const std::vector<colex::CellRect> cells = {
        {20, 10, 10, 10}, {0, 10, 10, 10}, {20, 0, 10, 10}, {0, 0, 10, 10},
    };

    const colex::Sequence sequence = colex::SequenceManager{}.sequence(cells);
    REQUIRE(sequence.rows == 2);
    REQUIRE(sequence.columns == 2);
    REQUIRE(sequence.size() == 4);

    require_xy(sequence.entries[0], 0, 0);
    require_xy(sequence.entries[1], 20, 0);
    require_xy(sequence.entries[2], 0, 10);
    require_xy(sequence.entries[3], 20, 10);

    for (std::size_t i = 0; i < sequence.entries.size(); ++i) {
        REQUIRE(sequence.entries[i].index == static_cast<int>(i) + 1);
        REQUIRE(sequence.entries[i].row == static_cast<int>(i / 2));
        REQUIRE(sequence.entries[i].column == static_cast<int>(i % 2));
    }
}

TEST_CASE("reading order groups rows by y proximity", "[sequence]") {
    const std::vector<colex::CellRect> cells = {
        {40, 1, 50, 20}, {0, 0, 30, 20}, {40, 44, 50, 25}, {0, 45, 30, 25},
    };

    const colex::Sequence sequence = colex::SequenceManager{}.sequence(cells);
    REQUIRE(sequence.rows == 2);
    REQUIRE(sequence.columns == 2);
    REQUIRE(sequence.size() == 4);

    require_xy(sequence.entries[0], 0, 0);
    require_xy(sequence.entries[1], 40, 1);
    require_xy(sequence.entries[2], 0, 45);
    require_xy(sequence.entries[3], 40, 44);
}

TEST_CASE("reading order handles single row and single column", "[sequence]") {
    const std::vector<colex::CellRect> row_cells = {{20, 0, 10, 10}, {0, 0, 10, 10}};
    const colex::Sequence row = colex::SequenceManager{}.sequence(row_cells);
    REQUIRE(row.rows == 1);
    REQUIRE(row.columns == 2);
    require_xy(row.entries[0], 0, 0);
    require_xy(row.entries[1], 20, 0);

    const std::vector<colex::CellRect> column_cells = {{0, 20, 10, 10}, {0, 0, 10, 10}};
    const colex::Sequence column = colex::SequenceManager{}.sequence(column_cells);
    REQUIRE(column.rows == 2);
    REQUIRE(column.columns == 1);
    require_xy(column.entries[0], 0, 0);
    require_xy(column.entries[1], 0, 20);
}

TEST_CASE("reading order is deterministic regardless of input order", "[sequence]") {
    const std::vector<colex::CellRect> first = {
        {20, 0, 10, 10}, {0, 10, 10, 10}, {0, 0, 10, 10}, {20, 10, 10, 10}};
    const std::vector<colex::CellRect> second = {
        {0, 0, 10, 10}, {20, 10, 10, 10}, {20, 0, 10, 10}, {0, 10, 10, 10}};

    const colex::Sequence a = colex::SequenceManager{}.sequence(first);
    const colex::Sequence b = colex::SequenceManager{}.sequence(second);
    REQUIRE(a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        REQUIRE(a.entries[i].cell == b.entries[i].cell);
        REQUIRE(a.entries[i].row == b.entries[i].row);
        REQUIRE(a.entries[i].column == b.entries[i].column);
    }
}

TEST_CASE("sequence keeps similar and duplicate rectangles", "[sequence]") {
    const std::vector<colex::CellRect> cells = {
        {0, 0, 20, 20}, {20, 0, 20, 20}, {0, 0, 20, 20},
    };

    const colex::Sequence sequence = colex::SequenceManager{}.sequence(cells);
    REQUIRE(sequence.size() == 3);
}

TEST_CASE("validate_sequence accepts a well-formed sequence", "[sequence][validation]") {
    const std::vector<colex::CellRect> cells = {{0, 0, 20, 20}, {20, 0, 20, 20}};
    const colex::Sequence sequence = colex::SequenceManager{}.sequence(cells);

    REQUIRE(colex::validate_sequence(sequence, {40, 20}).empty());
}

TEST_CASE("validate_sequence reports ordering and structural problems", "[sequence][validation]") {
    REQUIRE_FALSE(colex::validate_sequence(colex::Sequence{}, {40, 20}).empty());

    colex::Sequence out_of_order;
    out_of_order.rows = 1;
    out_of_order.columns = 2;
    out_of_order.entries.push_back({{20, 0, 20, 20}, 0, 1, 1});
    out_of_order.entries.push_back({{0, 0, 20, 20}, 0, 0, 2});
    REQUIRE_FALSE(colex::validate_sequence(out_of_order, {40, 20}).empty());

    colex::Sequence out_of_bounds;
    out_of_bounds.rows = 1;
    out_of_bounds.columns = 1;
    out_of_bounds.entries.push_back({{100, 100, 20, 20}, 0, 0, 1});
    REQUIRE_FALSE(colex::validate_sequence(out_of_bounds, {40, 20}).empty());

    colex::Sequence wrong_count;
    wrong_count.rows = 2;
    wrong_count.columns = 2;
    wrong_count.entries.push_back({{0, 0, 20, 20}, 0, 0, 1});
    REQUIRE_FALSE(colex::validate_sequence(wrong_count, {40, 20}).empty());

    colex::Sequence duplicated;
    duplicated.rows = 1;
    duplicated.columns = 2;
    duplicated.entries.push_back({{0, 0, 20, 20}, 0, 0, 1});
    duplicated.entries.push_back({{0, 0, 20, 20}, 0, 1, 2});
    REQUIRE_FALSE(colex::validate_sequence(duplicated, {40, 20}).empty());
}

TEST_CASE("sequence manager supports injected ordering strategies", "[sequence]") {
    const std::vector<colex::CellRect> cells = {{0, 0, 10, 10}, {20, 0, 10, 10}};

    const colex::SequenceManager manager(std::make_unique<ReverseStrategy>());
    REQUIRE(manager.strategy_name() == "reverse");

    const colex::Sequence sequence = manager.sequence(cells);
    REQUIRE(sequence.size() == 2);
    REQUIRE(sequence.entries.front().cell == cells.back());
    REQUIRE(sequence.entries.back().cell == cells.front());
}
