#pragma once
#include <array>
#include <cstdint>
#include <memory>

#include "Scene/Text/Font.hpp"
#include "Scene/Program/ProgramImage.hpp"
#include "Scene/Text/Text.hpp"

namespace scene {

struct ColdFontOut {
    FontState state;
    FontCache cache;
    std::array<int32_t, 8> widths{};
};

ColdFontOut coldFont(std::shared_ptr<const ProgramImage> program, std::shared_ptr<const TextData> textData, std::shared_ptr<const Font> font, bool pal, uint32_t gsAllocator);

}
