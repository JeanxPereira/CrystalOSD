#include <vector>

#include "Scene/Browser/PadRepeat.hpp"
#include "../Check.hpp"

using namespace scene::browser;

namespace {

std::vector<int32_t> fires(bool pal, uint32_t bit, int32_t frames) {
    PadRepeat repeat;
    std::vector<int32_t> out;
    for (int32_t f = 0; f < frames; ++f)
        if (repeat.step(bit, f == 0 ? bit : 0, pal) & bit) out.push_back(f);
    return out;
}

}

int main() {
    CHECK((fires(false, 0x8000, 50) == std::vector<int32_t>{0, 23, 31, 39, 47}));
    CHECK((fires(true, 0x8000, 40) == std::vector<int32_t>{0, 19, 26, 33}));
    CHECK((fires(false, 0x20, 32) == std::vector<int32_t>{0, 23, 31}));

    PadRepeat repeat;
    CHECK(repeat.step(0, 0x2000, false) == 0x2000);
    CHECK(repeat.step(0, 0, false) == 0);
    for (int32_t f = 0; f < 10; ++f) repeat.step(0x2000, f == 0 ? 0x2000 : 0, false);
    repeat.step(0, 0, false);
    uint32_t word = 0;
    for (int32_t f = 0; f < 24; ++f) word = repeat.step(0x2000, f == 0 ? 0x2000 : 0, false);
    CHECK(word == 0x2000);

    PadRepeat both;
    std::vector<uint32_t> words;
    for (int32_t f = 0; f < 40; ++f) {
        const uint32_t held = 0x2000 | (f >= 5 ? 0x4000 : 0);
        const uint32_t edge = (f == 0 ? 0x2000 : 0) | (f == 5 ? 0x4000 : 0);
        words.push_back(both.step(held, edge, false));
    }
    CHECK(words[23] == 0x2000);
    CHECK(words[28] == 0x4000);
    CHECK(words[31] == 0x2000);
    return 0;
}
