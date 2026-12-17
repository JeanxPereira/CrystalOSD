#pragma once
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "Assets/Bytes.hpp"

namespace audio::driver {

class SoundFile {
public:
    SoundFile() = default;
    SoundFile(int64_t address, assets::Bytes bytes) : m_address(address), m_bytes(std::move(bytes)) {}

    int64_t address() const { return m_address; }
    uint8_t u8(int64_t at) const { return m_bytes[check(at, 1)]; }
    uint16_t u16(int64_t at) const { return assets::le16(m_bytes, check(at, 2)); }
    uint32_t u32(int64_t at) const { return assets::le32(m_bytes, check(at, 4)); }
    void write32(int64_t at, uint32_t value) {
        const size_t i = check(at, 4);
        for (size_t k = 0; k < 4; ++k) m_bytes[i + k] = uint8_t(value >> (8 * k));
    }

private:
    size_t check(int64_t at, int64_t length) const {
        if (at < 0 || at + length > int64_t(m_bytes.size())) throw std::runtime_error("sound file read out of range");
        return size_t(at);
    }

    int64_t m_address = 0;
    assets::Bytes m_bytes;
};

}
