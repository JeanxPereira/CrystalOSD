#include "Audio/Spu2/Adpcm.hpp"

#include <algorithm>
#include <cstring>

namespace audio::spu2 {

namespace {

constexpr int kForward[8] = {0, 60, 115, 98, 122, 0, 0, 0};
constexpr int kBackward[8] = {0, 0, -52, -55, -60, 0, 0, 0};

int16_t clamp16(int32_t x) { return int16_t(std::clamp(x, -32768, 32767)); }

constexpr uint32_t kCacheBits = 8;
constexpr size_t kCacheEntries = size_t(1) << kCacheBits;

}

AdpcmBlock decodeBlock(const uint8_t* block, AdpcmState& state) {
    AdpcmBlock out{};
    const int shift = block[0] & 15;
    const int filter = block[0] >> 4 & 7;
    out.loopEnd = block[1] & 1;
    out.loopRepeat = block[1] & 2;
    out.loopStart = block[1] & 4;
    int32_t older = state.prev2, newer = state.prev1;
    for (int i = 0; i < 28; ++i) {
        const int nibble = block[2 + i / 2] >> (i & 1 ? 4 : 0) & 15;
        const int32_t raw = int16_t(nibble << 12) >> shift;
        const int32_t predicted = (newer * kForward[filter] + older * kBackward[filter] + 32) >> 6;
        const int16_t sample = clamp16(raw + predicted);
        out.pcm[i] = sample;
        older = newer;
        newer = sample;
    }
    state.prev1 = newer;
    state.prev2 = older;
    return out;
}

AdpcmCache::AdpcmCache() : m_entries(kCacheEntries) {}

const std::array<int16_t, 28>& AdpcmCache::decode(const uint8_t* block, AdpcmState& state) {
    uint64_t low, high;
    std::memcpy(&low, block, 8);
    std::memcpy(&high, block + 8, 8);
    const uint64_t key = (low * 0x9E3779B97F4A7C15ull) ^ (high * 0xC2B2AE3D27D4EB4Full) ^ (uint64_t(uint32_t(state.prev1)) << 32 | uint32_t(state.prev2)) * 0x165667B19E3779F9ull;
    Entry& entry = m_entries[(key ^ key >> 29) * 0xD6E8FEB86659FD93ull >> (64 - kCacheBits)];
    if (!entry.valid || entry.low != low || entry.high != high || entry.prev1 != state.prev1 || entry.prev2 != state.prev2) {
        entry.low = low;
        entry.high = high;
        entry.prev1 = state.prev1;
        entry.prev2 = state.prev2;
        AdpcmState next = state;
        entry.pcm = decodeBlock(block, next).pcm;
        entry.nextPrev1 = next.prev1;
        entry.nextPrev2 = next.prev2;
        entry.valid = true;
    }
    state.prev1 = entry.nextPrev1;
    state.prev2 = entry.nextPrev2;
    return entry.pcm;
}

}
