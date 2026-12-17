#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace audio::spu2 {

struct AdpcmState {
    int32_t prev1 = 0, prev2 = 0;
};

struct AdpcmBlock {
    std::array<int16_t, 28> pcm;
    bool loopStart, loopEnd, loopRepeat;
};

AdpcmBlock decodeBlock(const uint8_t* block, AdpcmState& state);

class AdpcmCache {
public:
    AdpcmCache();
    const std::array<int16_t, 28>& decode(const uint8_t* block, AdpcmState& state);

private:
    struct Entry {
        uint64_t low = 0, high = 0;
        int32_t prev1 = 0, prev2 = 0;
        int32_t nextPrev1 = 0, nextPrev2 = 0;
        bool valid = false;
        std::array<int16_t, 28> pcm{};
    };

    std::vector<Entry> m_entries;
};

}
