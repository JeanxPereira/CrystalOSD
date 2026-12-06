#include "Scene/Opening/TowerVertices.hpp"

#include "Scene/Math/Numeric.hpp"
#include "Scene/Opening/Vu0.hpp"

namespace scene::opening {

void towerVertices(const TowerShape& shape, const TowerCell& cell, std::vector<Vertex>& out) {
    Mat4 matrix;
    for (int i = 0; i < 4; ++i) matrix[i] = Vu0::apply(cell.worldToScreen, cell.local[i]);
    const float corners[4][2] = {{cell.low, cell.low}, {cell.high, cell.low}, {cell.low, cell.high}, {cell.high, cell.high}};
    std::array<int32_t, 4> colour{};
    for (int face = 0; face < 6; ++face) {
        std::array<Vertex, 4> strip;
        std::array<bool, 4> kicked;
        int wait = 0;
        for (int i = 0; i < 4; ++i) {
            const float z = shape.signs[face * 4 + i] != 0 ? cell.height : static_cast<float>(0.0 - static_cast<double>(cell.height));
            const Vec4& corner = shape.position[face][i];
            const Vec4 p = Vu0::apply(matrix, {corner[0], corner[1], z, corner[3]});
            Vec4 n = Vu0::apply(cell.normal, shape.normal[face][i]);
            const float tone = 0 < z ? 0.0f : shape.top[face] ? cell.light : cell.side;
            const Vec4 tint{tone, tone, tone, 128.0f};
            const float q = quotientOrMax(1.0f, p[3]);
            const Vec4 place{p[0] * q, p[1] * q, p[2] * q, p[3]};
            for (float& x : n) x = x > 0 ? x : 0;
            bool inside = true;
            for (int k : {0, 1, 3}) inside = inside && shape.low[k] - place[k] < 0 && place[k] - shape.high[k] < 0;
            if (inside) {
                kicked[i] = wait <= 0;
                wait -= 1;
                const Vec4 lit = Vu0::apply(shape.light, n);
                for (int k = 0; k < 4; ++k) colour[k] = toInt(tint[k] * lit[k]);
            } else {
                kicked[i] = false;
                wait = 3;
            }
            Vertex& v = strip[i];
            v.u = corners[i][0] * q;
            v.v = corners[i][1] * q;
            v.q = 1.0f * q;
            v.r = static_cast<uint8_t>(colour[0]);
            v.g = static_cast<uint8_t>(colour[1]);
            v.b = static_cast<uint8_t>(colour[2]);
            v.a = static_cast<uint8_t>(colour[3]);
            v.x = static_cast<float>(static_cast<uint32_t>(toInt(place[0] * 16.0f)) & 0xffff) / 16.0f - kTowerOffsetX;
            v.y = static_cast<float>(static_cast<uint32_t>(toInt(place[1] * 16.0f)) & 0xffff) / 16.0f - kTowerOffsetY;
            v.z = static_cast<uint32_t>(toInt(place[2] * 16.0f)) >> 4;
        }
        for (int i = 2; i < 4; ++i) {
            if (!kicked[i]) continue;
            for (int k = i - 2; k <= i; ++k) out.push_back(strip[k]);
        }
    }
}

}
