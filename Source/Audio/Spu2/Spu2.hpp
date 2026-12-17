#pragma once
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "Assets/Bytes.hpp"
#include "Audio/Spu2/Adpcm.hpp"
#include "Audio/Spu2/Core.hpp"
#include "Audio/Spu2/Gauss.hpp"
#include "Audio/Spu2/Reverb.hpp"

namespace audio::spu2 {

inline constexpr uint32_t kBase = 0x1F900000, kRamBytes = 0x200000, kRegBytes = 0x10000;

struct StageSample {
    std::array<int32_t, 24> field{};
};

class Spu2 {
public:
    Spu2();
    void write(uint32_t address, uint16_t value);
    const assets::Bytes& ram() const { return m_ram; }
    void loadRam(const assets::Bytes& image);
    void clearRam(uint32_t byteAddress, uint64_t bytes);
    const Core& core(int index) const { return m_core[index]; }
    const Voice& voice(int core, int voice) const { return m_core[core].voices[voice]; }
    void setTicks(uint32_t ticks) { m_ticks = ticks; }
    void setInterpolation(Interpolation interpolation) { m_interpolation = interpolation; }
    Interpolation interpolation() const { return m_interpolation; }
    StageSample mix();
    int16_t finalLeft() const;
    int16_t finalRight() const;

private:
    friend struct Mixer;
    uint8_t* slot(uint32_t offset) const;
    void writeRegister(uint32_t offset, uint16_t value);
    void dataPort(Core& core, uint16_t value);
    void writeRamWord(uint32_t wordAddress, uint16_t value);

    assets::Bytes m_ram;
    std::array<uint8_t, kRegBytes> m_raw{};
    std::array<Core, 2> m_core;
    AdpcmCache m_adpcm;
    std::array<uint16_t, 8> m_spdif{};
    uint16_t m_outPos = 0;
    uint32_t m_ticks = 0;
    Interpolation m_interpolation = Interpolation::Gauss;
    int m_playMode = 0;
    std::pair<int16_t, int16_t> m_final{0, 0};
};

}
