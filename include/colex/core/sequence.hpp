#pragma once

#include "colex/core/types.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace colex {

struct SequencedCell {
    CellRect cell;
    int row = 0;
    int column = 0;
    int index = 0;
};

struct Sequence {
    std::vector<SequencedCell> entries;
    int rows = 0;
    int columns = 0;

    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    [[nodiscard]] bool empty() const noexcept {
        return entries.empty();
    }
};

class SequenceManager {
public:
    [[nodiscard]] Sequence sequence(const std::vector<CellRect>& cells) const;
};

[[nodiscard]] std::vector<std::string> validate_sequence(const Sequence& sequence,
                                                         ImageDimensions image_size);

}  // namespace colex
