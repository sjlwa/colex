#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace colex {

struct ImageDimensions {
    int width = 0;
    int height = 0;

    [[nodiscard]] constexpr bool empty() const noexcept {
        return width <= 0 || height <= 0;
    }

    [[nodiscard]] constexpr long long pixel_count() const noexcept {
        return empty() ? 0LL : static_cast<long long>(width) * static_cast<long long>(height);
    }

    friend bool operator==(const ImageDimensions&, const ImageDimensions&) = default;
};

struct CellRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] constexpr int right() const noexcept {
        return x + width;
    }

    [[nodiscard]] constexpr int bottom() const noexcept {
        return y + height;
    }

    [[nodiscard]] constexpr int area() const noexcept {
        return empty() ? 0 : width * height;
    }

    [[nodiscard]] constexpr bool empty() const noexcept {
        return width <= 0 || height <= 0;
    }

    [[nodiscard]] constexpr bool contains(int px, int py) const noexcept {
        return px >= x && px < right() && py >= y && py < bottom();
    }

    [[nodiscard]] constexpr bool intersects(const CellRect& other) const noexcept {
        if (empty() || other.empty()) {
            return false;
        }
        return x < other.right() && other.x < right() && y < other.bottom() && other.y < bottom();
    }

    [[nodiscard]] constexpr CellRect intersection(const CellRect& other) const noexcept {
        if (!intersects(other)) {
            return {};
        }
        const int left = std::max(x, other.x);
        const int top = std::max(y, other.y);
        const int right_edge = std::min(right(), other.right());
        const int bottom_edge = std::min(bottom(), other.bottom());
        return {left, top, right_edge - left, bottom_edge - top};
    }

    friend bool operator==(const CellRect&, const CellRect&) = default;
};

struct DetectionOptions {
    double min_confidence = 0.5;
    int min_cell_size = 16;
    int max_cells = 4096;
};

struct DetectionResult {
    std::vector<CellRect> cells;
    int rows = 0;
    int columns = 0;
    double confidence = 0.0;
    ImageDimensions image_size;
    std::string strategy;
    std::vector<std::string> warnings;

    [[nodiscard]] std::size_t cell_count() const noexcept {
        return cells.size();
    }

    [[nodiscard]] bool has_grid() const noexcept {
        return rows > 0 && columns > 0 && !cells.empty();
    }
};

}  // namespace colex
