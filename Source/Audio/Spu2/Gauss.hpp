#pragma once
#include <algorithm>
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

enum class Interpolation { Gauss, Cubic };

inline int32_t interpolateCubic(const std::array<int16_t, 4>& samples, uint32_t phase) {
    const int64_t p0 = samples[0], p1 = samples[1], p2 = samples[2], p3 = samples[3];
    const int64_t t = phase & 0xFFF;
    const int64_t a = 3 * (p1 - p2) + p3 - p0;
    const int64_t b = 2 * p0 - 5 * p1 + 4 * p2 - p3;
    const int64_t c = p2 - p0;
    const int64_t scaled = (2 * p1 << 36) + t * ((c << 24) + t * ((b << 12) + t * a));
    const int64_t out = (scaled + (int64_t(1) << 36)) >> 37;
    return int32_t(std::clamp<int64_t>(out, INT16_MIN, INT16_MAX));
}

}
