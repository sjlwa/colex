#include "colex/core/sequence.hpp"

#include <fmt/format.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace colex {
namespace {

[[nodiscard]] double median_height(std::vector<int> values) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 != 0) {
        return static_cast<double>(values[middle]);
    }
    return 0.5 * (static_cast<double>(values[middle - 1]) + static_cast<double>(values[middle]));
}

}  // namespace

std::string_view ReadingOrderStrategy::name() const noexcept {
    return "reading-order";
}

Sequence ReadingOrderStrategy::order(const std::vector<CellRect>& cells) const {
    Sequence sequence;
    if (cells.empty()) {
        return sequence;
    }

    std::vector<CellRect> sorted = cells;
    std::sort(sorted.begin(), sorted.end(), [](const CellRect& left, const CellRect& right) {
        if (left.y != right.y) {
            return left.y < right.y;
        }
        return left.x < right.x;
    });

    std::vector<int> heights;
    heights.reserve(sorted.size());
    for (const CellRect& cell : sorted) {
        heights.push_back(cell.height);
    }
    const int tolerance = std::max(2, static_cast<int>(median_height(heights) * 0.5));

    std::size_t start = 0;
    int row = 0;
    while (start < sorted.size()) {
        const int row_y = sorted[start].y;
        std::size_t end = start + 1;
        while (end < sorted.size() && std::abs(sorted[end].y - row_y) <= tolerance) {
            ++end;
        }

        std::sort(sorted.begin() + static_cast<std::ptrdiff_t>(start),
                  sorted.begin() + static_cast<std::ptrdiff_t>(end),
                  [](const CellRect& left, const CellRect& right) {
                      if (left.x != right.x) {
                          return left.x < right.x;
                      }
                      return left.y < right.y;
                  });

        for (std::size_t i = start; i < end; ++i) {
            sequence.entries.push_back(
                {sorted[i], row, static_cast<int>(i - start),
                 static_cast<int>(sequence.entries.size()) + 1});
        }

        ++row;
        start = end;
    }

    sequence.rows = row;
    for (const SequencedCell& entry : sequence.entries) {
        sequence.columns = std::max(sequence.columns, entry.column + 1);
    }
    return sequence;
}

SequenceManager::SequenceManager(std::unique_ptr<OrderingStrategy> strategy)
    : strategy_(std::move(strategy)) {
    if (!strategy_) {
        throw std::invalid_argument("ordering strategy must not be null");
    }
}

Sequence SequenceManager::sequence(const std::vector<CellRect>& cells) const {
    return strategy_->order(cells);
}

std::string_view SequenceManager::strategy_name() const noexcept {
    return strategy_->name();
}

std::vector<std::string> validate_sequence(const Sequence& sequence,
                                           ImageDimensions image_size) {
    std::vector<std::string> warnings;
    if (sequence.entries.empty()) {
        warnings.emplace_back("sequence is empty");
        return warnings;
    }

    for (std::size_t i = 0; i < sequence.entries.size(); ++i) {
        const SequencedCell& entry = sequence.entries[i];
        if (entry.index != static_cast<int>(i) + 1) {
            warnings.push_back(
                fmt::format("entry {} has non-contiguous index {}", i, entry.index));
        }
        if (entry.row < 0 || entry.column < 0) {
            warnings.push_back(fmt::format("entry {} has a negative grid position", i));
        }
        if (sequence.rows > 0 && entry.row >= sequence.rows) {
            warnings.push_back(fmt::format("entry {} row {} is outside grid rows {}", i, entry.row,
                                           sequence.rows));
        }
        if (sequence.columns > 0 && entry.column >= sequence.columns) {
            warnings.push_back(fmt::format("entry {} column {} is outside grid columns {}", i,
                                           entry.column, sequence.columns));
        }
        if (entry.cell.empty()) {
            warnings.push_back(fmt::format("entry {} has invalid cell dimensions", i));
        } else if (entry.cell.x < 0 || entry.cell.y < 0 ||
                   entry.cell.right() > image_size.width ||
                   entry.cell.bottom() > image_size.height) {
            warnings.push_back(fmt::format("entry {} cell exceeds image bounds", i));
        }
    }

    for (std::size_t i = 1; i < sequence.entries.size(); ++i) {
        const SequencedCell& previous = sequence.entries[i - 1];
        const SequencedCell& current = sequence.entries[i];
        if (current.row < previous.row ||
            (current.row == previous.row && current.column < previous.column)) {
            warnings.push_back(fmt::format("entry {} is out of reading order", i));
        }
    }

    std::set<std::tuple<int, int, int, int>> seen;
    for (const SequencedCell& entry : sequence.entries) {
        const auto key =
            std::make_tuple(entry.cell.x, entry.cell.y, entry.cell.width, entry.cell.height);
        if (!seen.insert(key).second) {
            warnings.push_back(fmt::format("entry at ({}, {}, {}x{}) is duplicated", entry.cell.x,
                                           entry.cell.y, entry.cell.width, entry.cell.height));
        }
    }

    if (sequence.rows > 0 && sequence.columns > 0 &&
        static_cast<std::size_t>(sequence.rows) * static_cast<std::size_t>(sequence.columns) !=
            sequence.entries.size()) {
        warnings.push_back(fmt::format("sequence has {} cells but grid {}x{} implies {}",
                                       sequence.entries.size(), sequence.rows, sequence.columns,
                                       sequence.rows * sequence.columns));
    }

    if (sequence.entries.size() <= 1024) {
        int overlap_count = 0;
        for (std::size_t i = 0; i < sequence.entries.size(); ++i) {
            for (std::size_t j = i + 1; j < sequence.entries.size(); ++j) {
                if (sequence.entries[i].cell.intersects(sequence.entries[j].cell)) {
                    ++overlap_count;
                }
            }
        }
        if (overlap_count > 0) {
            warnings.push_back(fmt::format("sequence contains {} overlapping cell pair(s)",
                                           overlap_count));
        }
    }

    return warnings;
}

}  // namespace colex
