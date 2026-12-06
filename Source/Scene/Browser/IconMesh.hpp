#pragma once
#include <cstdint>
#include <vector>

#include "Scene/Frame.hpp"

namespace scene::browser {

struct IconMesh {
    uint32_t shapes = 0, flags = 0, vertexCount = 0;
    std::vector<int16_t> positions, normals, uvs;
    std::vector<uint8_t> colours;
};

constexpr uint32_t kIconFlagIip = 1, kIconFlagTexture = 4;

}
