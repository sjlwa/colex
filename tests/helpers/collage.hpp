#pragma once

#include <opencv2/core.hpp>

#include <cstddef>
#include <vector>

namespace test_helpers {

inline cv::Scalar palette_color(int index) {
    static const std::vector<cv::Scalar> palette = {
        {40, 40, 200},  {40, 180, 60},  {200, 80, 40},  {60, 160, 220},
        {180, 60, 200}, {220, 200, 50}, {30, 120, 120}, {150, 150, 20},
    };
    return palette[static_cast<std::size_t>(index) % palette.size()];
}

struct CollageSpec {
    std::vector<int> column_widths{60, 60, 60};
    std::vector<int> row_heights{50, 50};
    int gap_x = 8;
    int gap_y = 8;
    int left = 20;
    int top = 15;
    int right = 25;
    int bottom = 18;
    cv::Scalar background{255, 255, 255};
};

inline cv::Mat make_collage(const CollageSpec& spec) {
    int width = spec.left + spec.right +
                spec.gap_x * (static_cast<int>(spec.column_widths.size()) - 1);
    int height = spec.top + spec.bottom +
                 spec.gap_y * (static_cast<int>(spec.row_heights.size()) - 1);
    for (const int column_width : spec.column_widths) {
        width += column_width;
    }
    for (const int row_height : spec.row_heights) {
        height += row_height;
    }

    cv::Mat image(height, width, CV_8UC3, spec.background);
    int y = spec.top;
    for (std::size_t row = 0; row < spec.row_heights.size(); ++row) {
        int x = spec.left;
        for (std::size_t column = 0; column < spec.column_widths.size(); ++column) {
            const cv::Rect cell{x, y, spec.column_widths[column], spec.row_heights[row]};
            image(cell).setTo(palette_color(
                static_cast<int>(row * spec.column_widths.size() + column)));
            x += spec.column_widths[column] + spec.gap_x;
        }
        y += spec.row_heights[row] + spec.gap_y;
    }
    return image;
}

}  // namespace test_helpers
