#include "ui/PixelIcons.h"

#include "render/HudGraphics.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace jades::ui {

namespace {

constexpr uint32_t kTransparent = 0x00000000u;

uint32_t heartColor(char pixel) {
    switch (pixel) {
    case '#':
        return 0xFF000000u;
    case 'R':
        return 0xFFFF1313u;
    case 'r':
        return 0xFFBB1313u;
    case 'H':
        return 0xFFFFC8C8u;
    default:
        return kTransparent;
    }
}

} // namespace

void drawHeart(render::HudGraphics& g, float x, float y, float cell) {
    static constexpr std::array<std::string_view, 9> kMask{
        "..##.##..",
        ".#RR#RR#.",
        "#RHRRRRR#",
        "#RRRRRRR#",
        "#rRRRRRr#",
        ".#rRRRr#.",
        "..#rRr#..",
        "...#r#...",
        "....#....",
    };

    for (size_t row = 0; row < kMask.size(); ++row) {
        for (size_t col = 0; col < kMask[row].size(); ++col) {
            uint32_t const color = heartColor(kMask[row][col]);
            if (color == kTransparent) {
                continue;
            }
            g.fill(
                x + static_cast<float>(col) * cell,
                y + static_cast<float>(row) * cell,
                x + static_cast<float>(col + 1) * cell,
                y + static_cast<float>(row + 1) * cell,
                color
            );
        }
    }
}

void drawUnavailableCross(render::HudGraphics& g, float x, float y, float cell) {
    static constexpr std::array<std::string_view, 4> kMask{
        "X..X",
        ".XX.",
        ".XX.",
        "X..X",
    };

    auto const drawMask = [&](float offsetX, float offsetY, uint32_t color) {
        for (size_t row = 0; row < kMask.size(); ++row) {
            for (size_t col = 0; col < kMask[row].size(); ++col) {
                if (kMask[row][col] != 'X') {
                    continue;
                }
                g.fill(
                    offsetX + x + static_cast<float>(col) * cell,
                    offsetY + y + static_cast<float>(row) * cell,
                    offsetX + x + static_cast<float>(col + 1) * cell,
                    offsetY + y + static_cast<float>(row + 1) * cell,
                    color
                );
            }
        }
    };

    drawMask(1.0f, 1.0f, 0xFF3E1515u);
    drawMask(0.0f, 0.0f, 0xFFFC5454u);
}

} // namespace jades::ui
