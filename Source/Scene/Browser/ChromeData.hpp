#pragma once
#include <array>
#include <cstdint>

namespace scene::browser {

struct BlendRow {
    int32_t a = 0, b = 0, c = 0, d = 0, table = 0;
};

struct ChromeData {
    std::array<BlendRow, 8> blendRows{};
    std::array<int32_t, 8> tileOffsets{};
    std::array<float, 8> saveTitleRatios{};
    float saveTitleScale = 0, saveLineScale = 0;
    std::array<std::array<int32_t, 4>, 8> guideX{};
};

}
