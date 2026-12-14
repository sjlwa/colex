#pragma once

#include "colex/core/types.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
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

class OrderingStrategy {
public:
    virtual ~OrderingStrategy() = default;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    [[nodiscard]] virtual Sequence order(const std::vector<CellRect>& cells) const = 0;
};

class ReadingOrderStrategy final : public OrderingStrategy {
public:
    [[nodiscard]] std::string_view name() const noexcept override;
    [[nodiscard]] Sequence order(const std::vector<CellRect>& cells) const override;
};

class SequenceManager {
public:
    explicit SequenceManager(
        std::unique_ptr<OrderingStrategy> strategy = std::make_unique<ReadingOrderStrategy>());

    [[nodiscard]] Sequence sequence(const std::vector<CellRect>& cells) const;
    [[nodiscard]] std::string_view strategy_name() const noexcept;

private:
    std::unique_ptr<OrderingStrategy> strategy_;
};

[[nodiscard]] std::vector<std::string> validate_sequence(const Sequence& sequence,
                                                         ImageDimensions image_size);

}  // namespace colex
