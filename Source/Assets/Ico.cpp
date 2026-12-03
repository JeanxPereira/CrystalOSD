#include "Assets/Ico.hpp"

#include <stdexcept>
#include <string>

namespace assets {

namespace {

uint32_t shapeCap(uint32_t shapes) {
    switch (shapes) {
        case 1: return 0x708;
        case 2: return 0x672;
        case 4: return 0x5dc;
        case 6: return 0x546;
        case 8: return 0x4b0;
        default: return 0;
    }
}

int16_t s16(View d, size_t at) { return static_cast<int16_t>(le16(d, at)); }

}  // namespace

Bytes rle16(View source, size_t bytes) {
    const size_t limit = bytes >> 1;
    Bytes out;
    size_t at = 0, used = 0;
    while (used < limit) {
        const int16_t n = s16(source, at);
        at += 2;
        used += 1;
        if (n > 0) {
            const uint16_t value = le16(source, at);
            at += 2;
            used += 1;
            if (out.size() + size_t(n) * 2 > kIcoTextureBytes) throw std::runtime_error("RLE16 gives more than 0x8000 bytes");
            for (int k = 0; k < n; ++k) {
                out.push_back(uint8_t(value));
                out.push_back(uint8_t(value >> 8));
            }
        } else if (n < 0) {
            const size_t count = size_t(-int(n));
            if (out.size() + count * 2 > kIcoTextureBytes) throw std::runtime_error("RLE16 gives more than 0x8000 bytes");
            if (at + count * 2 > source.size()) throw std::runtime_error("RLE16 reads past the end");
            for (size_t k = 0; k < count; ++k) {
                out.push_back(source[at]);
                out.push_back(source[at + 1]);
                at += 2;
            }
            used += count;
        }
    }
    return out;
}

// HDD OSD 0x23E488: the file's header against its size; the keyframe block read from the buffer, and the RLE block's size word
// counted when flags bits 2 and 3 are both set. Bytes past the file's end are the buffer's.
bool icoHeaderValid(View buf, size_t size) {
    if (size < 20 || buf.size() < size) return false;
    if (le32(buf, 0) != kIcoMagic) return false;
    const int64_t shapes = static_cast<int32_t>(le32(buf, 4));
    const int64_t vertices = static_cast<int32_t>(le32(buf, 16));
    if (shapes >= 9 || vertices >= 1801) return false;
    const int64_t stride = vertices * (8 * shapes + 16);
    const size_t keysAt = size_t(20 + stride);
    if (keysAt + 20 > buf.size()) return false;
    const int64_t tracks = static_cast<int32_t>(le32(buf, keysAt + 16));
    if (tracks >= 9) return false;
    int64_t end = stride + 40;
    size_t at = keysAt + 20;
    for (int64_t i = 0; i < tracks; ++i) {
        if (at + 8 > buf.size()) return false;
        const int64_t keys = static_cast<int32_t>(le32(buf, at + 4));
        if (keys >= 11) return false;
        end += keys * 8 + 8;
        at += size_t(keys * 8 + 8);
    }
    if ((le32(buf, 8) & 0xc) == 0xc) {
        if (at + 4 > buf.size()) return false;
        end += 4 + int64_t(le32(buf, at));
    }
    return int64_t(size) >= end;
}

Ico parseIco(View buf) { return parseIco(buf, buf.size()); }

Ico parseIco(View buf, size_t size) {
    Ico ico;
    ico.magic = le32(buf, 0);
    if (ico.magic != kIcoMagic) throw std::runtime_error("ico: magic");
    ico.shapes = le32(buf, 4);
    ico.flags = le32(buf, 8);
    ico.headerFloatBits = le32(buf, 12);
    if ((ico.headerFloatBits & 0x80000000u) && (ico.headerFloatBits & 0x7fffffffu) != 0) throw std::runtime_error("ico: negative float");
    const uint32_t cap = shapeCap(ico.shapes);
    if (cap == 0) throw std::runtime_error("ico: shape count");
    ico.vertexCount = le32(buf, 16);
    if (ico.vertexCount > cap) throw std::runtime_error("ico: vertex count");
    if (ico.vertexCount % 3 != 0) throw std::runtime_error("ico: vertex count % 3");
    const size_t stride = 8 * size_t(ico.shapes) + 16;
    ico.positions.reserve(size_t(ico.vertexCount) * ico.shapes * 3);
    for (uint32_t v = 0; v < ico.vertexCount; ++v) {
        const size_t at = kIcoHeaderBytes + v * stride;
        for (uint32_t k = 0; k < ico.shapes; ++k)
            for (uint32_t c = 0; c < 3; ++c) ico.positions.push_back(s16(buf, at + 8 * k + 2 * c));
        const size_t n = at + 8 * ico.shapes;
        for (uint32_t c = 0; c < 3; ++c) ico.normals.push_back(s16(buf, n + 2 * c));
        ico.uvs.push_back(s16(buf, n + 8));
        ico.uvs.push_back(s16(buf, n + 10));
        if (n + 16 > size) throw std::runtime_error("ico: read past the end");
        for (uint32_t c = 0; c < 4; ++c) ico.colours.push_back(buf[n + 12 + c]);
    }
    const size_t keysAt = kIcoHeaderBytes + ico.vertexCount * stride;
    size_t word = 0;
    const auto next = [&] { return le32(buf, keysAt + 4 * word++); };
    const uint32_t trackCount = next();
    if (trackCount != 1) throw std::runtime_error("ico: keyframes: track count " + std::to_string(trackCount));
    for (uint32_t t = 0; t < trackCount; ++t) {
        IcoTrack track;
        track.length = next();
        track.scaleBits = next();
        track.offset = next();
        const uint32_t shapeTracks = next();
        if (shapeTracks > 8) throw std::runtime_error("ico: keyframes: shape tracks " + std::to_string(shapeTracks));
        for (uint32_t j = 0; j < shapeTracks; ++j) {
            IcoKeyTrack key;
            key.shape = next();
            if (ico.shapes < key.shape) throw std::runtime_error("ico: keyframes: shape index " + std::to_string(key.shape));
            const uint32_t keys = next();
            if (keys > 10) throw std::runtime_error("ico: keyframes: key count " + std::to_string(keys));
            for (uint32_t k = 0; k < keys; ++k) {
                const uint32_t a = next();
                const uint32_t b = next();
                key.keys.push_back({a, b});
            }
            track.shapes.push_back(std::move(key));
        }
        ico.tracks.push_back(std::move(track));
    }
    const size_t textureAt = keysAt + 4 * word;
    if (ico.flags & kIcoFlagTexture) {
        if (!(ico.flags & kIcoFlagRle16)) {
            if (textureAt + kIcoTextureBytes > buf.size()) throw std::runtime_error("ico: read past the end");
            ico.texture.assign(buf.begin() + textureAt, buf.begin() + textureAt + kIcoTextureBytes);
        } else {
            const uint32_t size = le32(buf, textureAt);
            ico.texture = rle16(buf.subspan(textureAt + 4), size);
            if (ico.texture.size() != kIcoTextureBytes) throw std::runtime_error("ico: RLE16 gives " + std::to_string(ico.texture.size()) + " bytes");
        }
    }
    return ico;
}

Bytes Ico::textureRgba8() const {
    if (texture.empty()) return {};
    Bytes out(texture.size() * 2);
    const auto widen = [](uint32_t v) { return uint8_t((v << 3) | (v >> 2)); };
    for (size_t i = 0; i + 1 < texture.size(); i += 2) {
        const uint32_t p = uint32_t(texture[i]) | uint32_t(texture[i + 1]) << 8;
        uint8_t* px = &out[i * 2];
        px[0] = widen(p & 31);
        px[1] = widen((p >> 5) & 31);
        px[2] = widen((p >> 10) & 31);
        px[3] = (p & 0x8000) ? 255 : 0;
    }
    return out;
}

}
