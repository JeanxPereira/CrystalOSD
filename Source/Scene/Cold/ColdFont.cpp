#include "Scene/Cold/ColdFont.hpp"

#include <optional>
#include <type_traits>

#include "Scene/Math/Numeric.hpp"

namespace scene {

namespace {

constexpr int32_t kLanguages = 8;
constexpr int32_t kCacheBytes = 0x1000;
constexpr int32_t kCacheHead = 0x3A0;
constexpr int32_t kCacheEntry = 0x20;
constexpr int32_t kTextureBlocks = 4;
constexpr int32_t kCacheBlocks = 0x120;
constexpr int32_t kBlockShift = 6;
constexpr float kHalf = 0.5f;

}

ColdFontOut coldFont(std::shared_ptr<const MenuData> menuData, std::shared_ptr<const TextData> textData, std::shared_ptr<const Font> font, bool pal, uint32_t gsAllocator) {
    const RoundTowardZero truncating;
    TextInputs inputs;
    FontState& s = inputs.font;
    s.ratio = 1.0f;
    s.tv = (pal ? textData->palTvRatio : 1.0f) * kHalf;
    s.colour = {1.0f, 1.0f, 1.0f, 1.0f};
    s.blank = font->header16(0x54);
    s.ascent = font->header16(0x50);
    s.dirty = 1;
    s.matrix = {{{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};

    FontCache& cache = inputs.cache;
    cache.list.assign(static_cast<size_t>((kCacheBytes - kCacheHead) / kCacheEntry), FontCacheEntry{});
    cache.memory = static_cast<uint32_t>(kCacheBlocks << kBlockShift);
    cache.table = gsAllocator;
    cache.texture = gsAllocator + static_cast<uint32_t>(kTextureBlocks << kBlockShift);

    const FontCache cold = cache;
    FontCache laidOut = cold;
    laidOut.cells = 1;
    laidOut.cellW = 8;
    laidOut.cellH = 4;
    inputs.cache = laidOut;

    const TextData& strings = *textData;
    Text text(font, std::move(textData), std::move(menuData), inputs);
    ColdFontOut out;
    for (size_t language = 0; language < static_cast<size_t>(kLanguages); ++language) {
        int32_t widest = 0;
        for (size_t i = 0; i < strings.zoneNames.size(); ++i) {
            for (const int32_t id : {strings.zoneAltNames[i], strings.zoneNames[i]}) {
                const int32_t width = text.stringWidth(strings.languages[language].at(static_cast<size_t>(id)));
                if (width > widest) widest = width;
            }
        }
        out.widths[language] = widest;
    }
    out.state = text.font();
    out.cache = text.cache();
    out.cache.cells = cold.cells;
    out.cache.cellW = cold.cellW;
    out.cache.cellH = cold.cellH;
    return out;
}


}
