#pragma once
#include <array>
#include <cstdint>

namespace scene::browser {

constexpr int32_t padRepeatDelay(bool pal) { return pal ? 20 : 24; }
constexpr int32_t padRepeatPeriod(bool pal) { return pal ? 7 : 8; }

class PadRepeat {
public:
    // HDD OSD 0x253A18 (ROM 0x24D6A8): per bit, the counter restarts on the edge and on release, counts while held,
    // repeats at T and every P after (counter - T) % P == 0, wraps to T at T + P; the word is the repeats OR the edge.
    uint32_t step(uint32_t held, uint32_t edge, bool pal) {
        const int32_t delay = padRepeatDelay(pal), period = padRepeatPeriod(pal);
        uint32_t word = 0;
        for (uint32_t i = 0; i < 16; ++i) {
            const uint32_t bit = 1u << i;
            int32_t& c = m_counters[i];
            if (edge & bit) c = 0;
            if (!(held & bit)) {
                c = 0;
                continue;
            }
            ++c;
            if (c < delay) continue;
            if ((c - delay) % period == 0) word |= bit;
            if (c >= delay + period) c = delay;
        }
        return word | (edge & 0xffff);
    }

private:
    std::array<int32_t, 16> m_counters{};
};

}
