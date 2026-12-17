#pragma once
#include <array>
#include <cstdint>

namespace audio::spu2 {

extern const std::array<int16_t, 512> kGauss;

inline int16_t gaussTap(uint32_t index) { return kGauss[index & 0x1FF]; }

inline int32_t interpolate(const std::array<int16_t, 4>& samples, uint32_t counter) {
    const uint32_t i = (counter >> 4) & 0xFF;
    int32_t out = (gaussTap(0x0FF - i) * samples[0]) >> 15;
    out += (gaussTap(0x1FF - i) * samples[1]) >> 15;
    out += (gaussTap(0x100 + i) * samples[2]) >> 15;
    out += (gaussTap(i) * samples[3]) >> 15;
    return out;
}

}
