#include "Audio/Driver/State.hpp"

namespace audio::driver {

namespace {

constexpr int kEffectVoices = 24;

int32_t effectPitch(uint32_t u) {
    const int32_t x = int32_t(uint32_t(44100u * u));
    const int32_t hi = int32_t((int64_t(x) * 0x057619f1) >> 32);
    return (hi >> 10) + (x < 0 ? 1 : 0);
}

}

void Driver::State::effect(const DriverCommand& command) {
    const int64_t bankIndex = s16(command.words[0]);
    const int32_t effect = s16(command.words[1]);
    if (bankIndex < 0 || bankIndex >= kBankCount || !banks[bankIndex].file) return;
    const SoundFile& hd = *banks[bankIndex].file;
    const int64_t bdBase = banks[bankIndex].bd;
    const int64_t table = hd.u32(0x2c);
    if (hd.u32(table + 4) < uint32_t(effect)) return;
    const int64_t record = table + 0x20 + (int64_t(effect) << 6);

    int voice = -1;
    {
        int steal = -1;
        int free = -1;
        uint32_t released = 0;
        uint32_t lowest = 0x7fff;
        for (int i = 0; i < kEffectVoices; ++i) {
            const uint32_t e = feed.allocation(0, uint32_t(i)) & 0xffffu;
            if (((~busyMask) >> i) & 1) free = i;
            if (e < lowest) {
                lowest = e;
                steal = i;
            }
            if (e < 2) released |= uint32_t(1) << i;
        }
        int chosen;
        if (free == -1) {
            if (steal == -1) return;
            chosen = steal;
        } else {
            chosen = free;
        }
        busyMask = (busyMask & ~released) | (uint32_t(1) << chosen);
        voice = chosen;
    }

    const uint32_t master = hd.u32(table);
    const uint32_t left = (uint32_t(hd.u16(record)) * master) >> 7;
    const uint32_t right = (uint32_t(hd.u16(record + 2)) * master) >> 7;
    const int32_t pitch = effectPitch(hd.u16(record + 4));
    const uint32_t address = (uint32_t(bdBase) << 3) + hd.u32(record + 0x10);
    const bool wet = (hd.u16(record + 0xe) & 0x80) != 0;
    const uint32_t bit = uint32_t(1) << voice;
    setParam(0, voice, reg::Voll, left);
    setParam(0, voice, reg::Volr, right);
    setParam(0, voice, reg::Pitch, pitch);
    setAddr(0, voice, address);
    setParam(0, voice, reg::Adsr1, hd.u16(record + 8));
    setParam(0, voice, reg::Adsr2, hd.u16(record + 10));
    setSwitch(0, reg::Vmixel0, getSwitch(0, reg::Vmixel0) | (wet ? bit : 0));
    setSwitch(0, reg::Vmixer0, getSwitch(0, reg::Vmixer0) | (wet ? bit : 0));
    setSwitch(0, reg::Vmixel0, getSwitch(0, reg::Vmixel0) ^ (wet ? 0 : bit));
    setSwitch(0, reg::Vmixer0, getSwitch(0, reg::Vmixer0) ^ (wet ? 0 : bit));
    setSwitch(0, reg::Kon0, bit);
}

}
