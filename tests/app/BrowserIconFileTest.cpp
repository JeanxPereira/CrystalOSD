#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "Assets/Ico.hpp"
#include "Scene/Browser/IconSlots.hpp"
#include "../Check.hpp"

namespace {

using scene::browser::IconSlots;

void put32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
    for (int k = 0; k < 4; ++k) b[at + k] = uint8_t(v >> (8 * k));
}

std::vector<uint8_t> icon(uint32_t flags, size_t size) {
    std::vector<uint8_t> b(size, 0);
    b[2] = 1;
    put32(b, 4, 1);
    put32(b, 8, flags);
    put32(b, 12, 0x3f800000u);
    put32(b, 16, 3);
    for (size_t v = 0; v < 3; ++v)
        for (size_t k = 0; k < 4; ++k) b[20 + v * 24 + 20 + k] = uint8_t(10 * v + k);
    put32(b, 20 + 72, 1);
    return b;
}

}

int main() {
    const std::vector<uint8_t> shortFile = icon(7, 112);
    CHECK(assets::icoHeaderValid(shortFile, shortFile.size()));

    IconSlots fresh;
    const std::span<const uint8_t> zeroed = fresh.receive(shortFile);
    CHECK(zeroed.size() == scene::browser::kIconReadLimit);
    CHECK(assets::icoHeaderValid(zeroed, shortFile.size()));
    const assets::Ico blank = assets::parseIco(zeroed, shortFile.size());
    CHECK(blank.hasTexture() && blank.texture.size() == assets::kIcoTextureBytes && blank.texture[0] == 0 && blank.texture.back() == 0);
    CHECK(blank.vertexCount == 3 && blank.colours[4] == 10 && blank.colours[7] == 13);

    IconSlots used;
    std::vector<uint8_t> longer = icon(7, 112 + assets::kIcoTextureBytes);
    std::fill(longer.begin() + 112, longer.end(), uint8_t(0x5a));
    used.receive(longer);
    const std::span<const uint8_t> kept = used.receive(shortFile);
    const assets::Ico leftover = assets::parseIco(kept, shortFile.size());
    CHECK(leftover.texture.size() == assets::kIcoTextureBytes && leftover.texture[0] == 0x5a && leftover.texture.back() == 0x5a);

    const std::vector<uint8_t> tooShort = icon(7, 100);
    CHECK(!assets::icoHeaderValid(tooShort, tooShort.size()));
    bool thrown = false;
    try {
        assets::parseIco(fresh.receive(tooShort), 40);
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    CHECK(thrown);

    const assets::Ico strict = assets::parseIco(std::span<const uint8_t>(icon(3, 112)));
    CHECK(!strict.hasTexture());
    std::printf("BrowserIconFileTest: ok\n");
    return 0;
}
