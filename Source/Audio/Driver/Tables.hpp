#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Audio/Driver/SoundFile.hpp"

namespace audio::driver {

inline constexpr size_t kPitchEntries = 608;
inline constexpr size_t kPanEntries = 32;
inline constexpr size_t kRegisterBases = 86;
inline constexpr size_t kAttrBits = 8;
inline constexpr size_t kEffectModes = 10;
inline constexpr size_t kPresetFields = 32;

struct EffectPreset {
    uint32_t flags = 0;
    std::array<uint16_t, kPresetFields> values{};
};

struct Tables {
    std::array<uint16_t, kPitchEntries> pitch{};
    std::array<std::array<uint8_t, 2>, kPanEntries> pan{};
    std::array<uint32_t, kRegisterBases> registerBases{};
    std::array<uint16_t, kAttrBits> attrBits{};
    std::array<uint32_t, kEffectModes> effectSizes{};
    std::array<EffectPreset, kEffectModes> presets{};
};

struct Sources {
    Tables tables;
    std::vector<SoundFile> files;
};

}
