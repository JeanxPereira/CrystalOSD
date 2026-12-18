#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Scene/Frame.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::opening {

constexpr float kTowerOffsetX = 1728.0f, kTowerOffsetY = 1936.0f;

// What every tower shares, read from the program's template: the light matrix, the clip limits, six faces in the order the chain draws them, four corners each (x, y, w, the face normal and whether it sits at +height).
struct TowerShape {
    Mat4 light{};
    Vec4 low{}, high{};
    std::array<std::array<Vec4, 4>, 6> position{}, normal{};
    std::array<int32_t, 24> signs{};
    std::array<bool, 6> top{};
    float offsetX = kTowerOffsetX;
};

// What one cell sets: the matrices, the height, the lit and side brightness and the texture span.
struct TowerCell {
    Mat4 worldToScreen{}, local{}, normal{};
    float height = 0, light = 0, side = 0, low = 0, high = 0;
};

// Appends the cell's triangles: the vertices of each face's strip as the GS receives them (z is the packed XYZ2's Z, bits 4 up), the two triangles of a face only when their kick corner is inside the clip limits.
void towerVertices(const TowerShape& shape, const TowerCell& cell, std::vector<Vertex>& out);

}
