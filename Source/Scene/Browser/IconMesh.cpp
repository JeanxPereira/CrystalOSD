#include "Scene/Browser/IconMesh.hpp"

#include "Scene/Math/Arithmetic.hpp"

namespace scene::browser {

namespace {

constexpr float kPositionScale = 0.0009765625f;
constexpr float kNormalScale = 0.000244140625f;
constexpr uint32_t kOne = 0x3f800000u;

IconQuad scaled(int16_t x, int16_t y, int16_t z, float scale, uint32_t w) {
    return {floatBits(static_cast<float>(x) * scale), floatBits(static_cast<float>(y) * scale), floatBits(static_cast<float>(z) * scale), w};
}

}

// HDD OSD 0x0023B130 (0x0023B2EC..0x0023BA70): chunks of 3 * floor(floor(0x1F0 / (S + 6)) / 3) vertices, then the remainder;
// a chunk's header is [0x8000 | vertices, 0x30418000 | IIP << 18 | TME << 19 (and PRE, 0x4000, on the first chunk), 0x412, 0]; a
// vertex is its S positions (x y z scaled by 2^-10, w 1), its normal (2^-12, w 1), its uv (2^-12, 1, 0) and its colour bytes
// as floats.
std::vector<std::vector<IconQuad>> iconChunks(const IconMesh& mesh) {
    const uint32_t S = mesh.shapes;
    std::vector<std::vector<IconQuad>> out;
    if (S == 0) return out;
    const uint32_t chunk = 3 * ((0x1f0 / (S + 6)) / 3);
    const uint32_t full = mesh.vertexCount / chunk;
    const uint32_t rest = mesh.vertexCount - full * chunk;
    const uint32_t tagHigh = 0x30418000u | ((mesh.flags & kIconFlagIip) << 18) | (((mesh.flags >> 2) & 1u) << 19);
    uint32_t at = 0;
    const auto run = [&](uint32_t vertices, uint32_t index) {
        std::vector<IconQuad> quads;
        quads.push_back({0x8000u | vertices, index == 0 ? tagHigh | 0x4000u : tagHigh, 0x412u, 0u});
        for (uint32_t v = 0; v < vertices; ++v, ++at) {
            for (uint32_t s = 0; s < S; ++s) {
                const size_t p = (static_cast<size_t>(at) * S + s) * 3;
                quads.push_back(scaled(mesh.positions[p], mesh.positions[p + 1], mesh.positions[p + 2], kPositionScale, kOne));
            }
            const size_t n = static_cast<size_t>(at) * 3, t = static_cast<size_t>(at) * 2, c = static_cast<size_t>(at) * 4;
            quads.push_back(scaled(mesh.normals[n], mesh.normals[n + 1], mesh.normals[n + 2], kNormalScale, kOne));
            quads.push_back({floatBits(static_cast<float>(mesh.uvs[t]) * kNormalScale), floatBits(static_cast<float>(mesh.uvs[t + 1]) * kNormalScale), kOne, 0u});
            quads.push_back({floatBits(static_cast<float>(mesh.colours[c])), floatBits(static_cast<float>(mesh.colours[c + 1])), floatBits(static_cast<float>(mesh.colours[c + 2])),
                             floatBits(static_cast<float>(mesh.colours[c + 3]))});
        }
        out.push_back(std::move(quads));
    };
    for (uint32_t c = 0; c < full; ++c) run(chunk, c);
    if (rest != 0) run(rest, full);
    return out;
}

IconTriangles iconTriangles(const std::vector<IconQuad>& packet, IconGsState& state, float offsetX, float offsetY) {
    IconTriangles out;
    if (packet.empty()) return out;
    const IconQuad& tag = packet[0];
    const uint32_t vertices = tag[0] & 0x7fffu;
    if ((tag[1] >> 14) & 1u) state.prim = (tag[1] >> 15) & 0x7ffu;
    out.gouraud = (state.prim & 8u) != 0;
    out.textured = (state.prim & 16u) != 0;
    out.blend = (state.prim & 64u) != 0;
    out.antialias = (state.prim & 128u) != 0;
    if ((state.prim & 7u) != kIconPrimTriangle) return out;
    int32_t queued = 0;
    for (uint32_t v = 0; v < vertices && 3 + 3 * static_cast<size_t>(v) < packet.size(); ++v) {
        const IconQuad& st = packet[1 + 3 * static_cast<size_t>(v)];
        const IconQuad& rgba = packet[2 + 3 * static_cast<size_t>(v)];
        const IconQuad& xyz = packet[3 + 3 * static_cast<size_t>(v)];
        Vertex vertex;
        vertex.x = static_cast<float>(xyz[0] & 0xffffu) / 16.0f - offsetX;
        vertex.y = static_cast<float>(xyz[1] & 0xffffu) / 16.0f - offsetY;
        vertex.z = (xyz[2] >> 4) & 0xffffffu;
        vertex.u = asFloat(st[0]);
        vertex.v = asFloat(st[1]);
        vertex.q = asFloat(st[2]);
        vertex.r = static_cast<uint8_t>(rgba[0]);
        vertex.g = static_cast<uint8_t>(rgba[1]);
        vertex.b = static_cast<uint8_t>(rgba[2]);
        vertex.a = static_cast<uint8_t>(rgba[3]);
        out.vertices.push_back(vertex);
        if (++queued == 3) {
            queued = 0;
            if (((xyz[3] >> 15) & 1u) != 0) out.vertices.resize(out.vertices.size() - 3);
        }
    }
    return out;
}

}
