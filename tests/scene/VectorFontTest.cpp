#include <cstdio>
#include <filesystem>

#include "Assets/Bytes.hpp"
#include "Assets/Resources.hpp"
#include "../Check.hpp"
#include "Scene/Text/Font.hpp"
#include "Scene/Text/VectorFont.hpp"

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const assets::AssetSet decoded = assets::decodeFolder(argv[1]);
    const assets::Asset* fontAsset = decoded.find("FNTOSD");
    CHECK(fontAsset);
    const scene::Font console(fontAsset->data);
    const assets::Bytes file = assets::readFile(std::filesystem::path(argv[2]));
    const scene::VectorAtlas atlas = scene::buildVectorAtlas(file, console);

    size_t present = 0;
    for (int32_t code = 0; code < 256; ++code) present += atlas.find(code) != nullptr;
    CHECK(present >= 180 && present <= 189);
    CHECK(atlas.find('A') && atlas.find('g') && atlas.find(0xe9) && atlas.find('~'));
    CHECK(!atlas.find(' ') && !atlas.find(0xa0) && !atlas.find(0x100) && !atlas.find(-1));
    CHECK(atlas.pixels.size() == size_t(atlas.width) * atlas.height);

    const scene::VectorSlot& bar = *atlas.find('I');
    const auto at = [&](const scene::VectorSlot& slot, int32_t cellX, int32_t cellY) {
        return atlas.pixels[size_t(slot.y + float(cellY * scene::kVectorScale)) * atlas.width + size_t(slot.x + float(cellX * scene::kVectorScale))];
    };
    int32_t inside = 0;
    for (int32_t x = 0; x < 32; ++x) inside += at(bar, x, 22) > scene::kVectorOnEdge + 16;
    CHECK(inside >= 1 && inside <= 4);
    CHECK(at(bar, 0, 0) < 8);
    CHECK(at(bar, 16, 6) < scene::kVectorOnEdge);
    CHECK(at(bar, 16, 33) < scene::kVectorOnEdge);
    std::printf("vector font: %zu glyphs in %ux%u, the stem of I is %d console pixels across\n", present, atlas.width, atlas.height, inside);
    return 0;
}
