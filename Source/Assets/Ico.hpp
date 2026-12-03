#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Assets/Bytes.hpp"

namespace assets {

inline constexpr uint32_t kIcoMagic = 0x00010000;
inline constexpr uint32_t kIcoLimit = 0x51000;
inline constexpr uint32_t kIcoTextureWidth = 128, kIcoTextureHeight = 128;
inline constexpr size_t kIcoTextureBytes = size_t(kIcoTextureWidth) * kIcoTextureHeight * 2;
inline constexpr uint32_t kIcoHeaderBytes = 0x14;

inline constexpr uint32_t kIcoFlagIip = 1, kIcoFlagTexture = 4, kIcoFlagRle16 = 8;

struct IcoKeyTrack {
    uint32_t shape = 0;
    std::vector<std::array<uint32_t, 2>> keys;
    bool operator==(const IcoKeyTrack&) const = default;
};

struct IcoTrack {
    uint32_t length = 0, scaleBits = 0, offset = 0;
    std::vector<IcoKeyTrack> shapes;
    bool operator==(const IcoTrack&) const = default;
};

// A .ico member as module_browser_23B130 reads it; integers as stored.
// positions: vertex-major, then shape, then x y z (s16). normals: x y z. uvs: u v. colours: r g b a.
struct Ico {
    uint32_t magic = 0, shapes = 0, flags = 0, headerFloatBits = 0, vertexCount = 0;
    std::vector<int16_t> positions, normals, uvs;
    std::vector<uint8_t> colours;
    std::vector<IcoTrack> tracks;
    Bytes texture;
    bool hasTexture() const { return !texture.empty(); }
    int16_t position(uint32_t vertex, uint32_t shape, uint32_t axis) const { return positions[(size_t(vertex) * shapes + shape) * 3 + axis]; }
    // The PSMCT16 texture as RGBA8, 128 x 128: channels widened by (v << 3) | (v >> 2), alpha 255 when bit 15 is set.
    Bytes textureRgba8() const;
    bool operator==(const Ico&) const = default;
};

// Throws std::runtime_error naming the failed check where the console's parser returns -1.
Ico parseIco(View member);
// The console's file path: `buffer` is the whole shared read buffer and `size` the bytes the file filled; only the vertex block is
// checked against `size`, the keyframes and the texture are read from the buffer wherever they sit (HDD OSD 0x23B130).
Ico parseIco(View buffer, size_t size);
bool icoHeaderValid(View buffer, size_t size);
// func_0023BDC8 (HDD OSD 1.10U): halfword runs and literals; returns `bytes` bytes.
Bytes rle16(View source, size_t bytes);

}
