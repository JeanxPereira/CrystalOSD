#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace scene {

class Font;

constexpr int32_t kVectorScale = 4;
constexpr int32_t kVectorPad = 4;
constexpr int32_t kVectorOnEdge = 191;
constexpr float kVectorRange = 8.0f;

// Where a code's cell is in the atlas: the texel of the cell's top left corner (the console cell's pixel 0, 0).
struct VectorSlot {
    float x = 0, y = 0;
    bool present = false;
};

// The Latin glyphs of the console's first font block drawn from a vector font as signed distances (positive inside, kVectorRange
// console pixels across, kVectorOnEdge at the outline), kVectorScale texels to a console pixel, each cell
// kVectorPad console pixels larger on every side. Each glyph is set on the console glyph's baseline and centred where the console glyph's fill is.
struct VectorAtlas {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;
    std::vector<VectorSlot> slots;
    const VectorSlot* find(int32_t code) const { return code >= 0 && static_cast<size_t>(code) < slots.size() && slots[static_cast<size_t>(code)].present ? &slots[static_cast<size_t>(code)] : nullptr; }
};

VectorAtlas buildVectorAtlas(std::span<const uint8_t> fontFile, const Font& console);

}
