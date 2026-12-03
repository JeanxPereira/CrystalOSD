#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Scene/Frame.hpp"

namespace scene::browser {

using IconQuad = std::array<uint32_t, 4>;

struct IconMesh {
    uint32_t shapes = 0, flags = 0, vertexCount = 0;
    std::vector<int16_t> positions, normals, uvs;
    std::vector<uint8_t> colours;
};

constexpr uint32_t kIconFlagIip = 1, kIconFlagTexture = 4;

std::vector<std::vector<IconQuad>> iconChunks(const IconMesh& mesh);

struct IconGsState {
    uint32_t prim = 0;
};

constexpr uint32_t kIconPrimTriangle = 3;

struct IconTriangles {
    std::vector<Vertex> vertices;
    bool gouraud = false, textured = false, blend = false, antialias = false;
};
IconTriangles iconTriangles(const std::vector<IconQuad>& packet, IconGsState& state, float offsetX, float offsetY);

}
