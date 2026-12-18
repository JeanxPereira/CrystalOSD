#include "Scene/Opening/Towers.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "Scene/Math/Numeric.hpp"
#include "Scene/Opening/Flat.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::opening {

namespace {

constexpr int32_t kTowerTexture = 6;

std::string nameOf(const HistoryEntry& entry) {
    size_t n = 0;
    while (n < entry.name.size() && entry.name[n] != 0) ++n;
    return std::string(entry.name.data(), n);
}

}

Towers::Towers(const History& history, const TowerData& data) {
    m_origin = data.origin;
    m_rotation = data.rotation;
    m_shape.light = data.light;
    m_shape.low = data.low;
    m_shape.high = data.high;
    for (int n = 0; n < 6; ++n) {
        m_shape.top[n] = data.faces[n].index == 0;
        for (int v = 0; v < 4; ++v) {
            m_shape.position[n][v] = data.faces[n].position[v];
            m_shape.normal[n][v] = data.faces[n].normal[v];
            m_shape.signs[n * 4 + v] = data.signs[data.faces[n].index * 4 + v];
        }
    }
    const auto k = [&](int i) { return data.constants[i]; };
    m_side = k(6);
    m_degree = k(7);
    m_quarter = k(8);
    const float shift = k(10);
    const std::string& empty = data.emptyName;
    const auto& sways = data.sways;
    const auto& heights = data.heights;
    TowerTables& t = m_tables;
    for (size_t e = 0; e < history.size(); ++e) {
        const HistoryEntry& entry = history[e];
        if (nameOf(entry) == empty) continue;
        for (int cell = 0; cell < 6; ++cell) {
            const int32_t column = data.cells[e][cell].column;
            const int32_t row = data.cells[e][cell].row;
            if (column < 0 || column >= kTowerColumns || row < 0 || row >= kTowerRows) throw std::runtime_error("towers: a cell outside the grid");
            if (cell == entry.mainCell) {
                const int index = entry.count < 14 ? entry.count : ((entry.count - 14) % 10) + 4;
                t.sway[column][row] = sways[index];
                t.tall[column][row] = heights[index];
                t.flag[column][row] = 1;
            } else if ((entry.mask >> cell) & 1) {
                t.flag[column][row] = 1;
                t.tall[column][row] = 1;
                t.sway[column][row] = 1;
            }
        }
    }
    for (int c = 0; c < kTowerColumns; ++c)
        for (int r = 0; r < kTowerRows; ++r) {
            const Vec4& s = data.source[c][r];
            Vec4 p{(s[0] + shift) * 4, (s[1] - 6.5f) * 4, (s[2] + 4) * 12 + 150, s[3]};
            float h = static_cast<float>(t.tall[c][r]) * 30;
            if (h < 3) h = 3;
            const float factor = t.sway[c][r];
            p[2] = p[2] + (factor * 30 - h);
            if (1 <= factor) {
                t.sway[c][r] = 1;
                t.fade[c][r] = 0;
            } else {
                t.fade[c][r] = toInt((1.0f - factor) * 128);
            }
            t.place[c][r] = p;
            t.height[c][r] = h;
        }

    const float radius2 = k(0), step = k(1), base = k(2), a = k(3), b = k(4), scale = k(5);
    const float R = std::sqrt(radius2);
    for (int i = 0; i < 20; ++i) {
        const int s6 = 2 * i - 20;
        const float row = static_cast<float>(s6) * step * 0.5f;
        for (int j = 0; j < 20; ++j) {
            const int s4 = 2 * j - 20;
            const float y = row + base;
            const float dy = -y;
            const float x = static_cast<float>(s4) * step * 0.5f + base;
            const float dx = a - x;
            float d = std::sqrt(dx * dx + dy * dy);
            d = d + d;
            float first = quotientOrMax((R - d) * 255, R);
            first = first < 32 ? 32.0f : 255 < first ? 255.0f : first;
            const float y2 = row + base;
            const float x2 = x;
            const float ey = step - y2, ex = b - x2;
            const float d2 = std::sqrt(ex * ex + ey * ey) * 4;
            const float second = quotientOrMax((R - d2) * 255, R) * 0.5f;
            float total = second < 32 ? first + 32 : 255 < second ? first + 255 : first + second;
            const int wobble = (((j + i) * j / (i + 1)) % 11 - 5) * 10;
            total = total * scale - static_cast<float>(wobble);
            m_brightness[j][i] = total < 32 ? 32.0f : 220 < total ? 220.0f : total;
        }
    }
}

float Towers::swing(int32_t counter) const {
    const float angle = static_cast<float>((counter % 360) - 180) * m_degree;
    return std::sin(angle);
}

TowerCell Towers::cell(int32_t column, int32_t row, float sine, const TowerMatrices& matrices) const {
    const int s0 = column + 3, s2 = row + 6, s5 = row + 7, s1 = s0 + s2;
    const int turn = (s1 * s0 / s5) % 4;
    const float swingAngle = sine * 10 * m_degree;
    const float turned = static_cast<float>(turn) * m_quarter;
    const float twist = m_tables.sway[column][row] != 1 ? swingAngle + turned : turned;
    const Vec4 rot{m_rotation[0], m_rotation[1], m_rotation[2] + twist, m_rotation[3]};
    const Mat4 rotated = Matrix::rotate(matrices.base, rot);
    const Vec4& place = m_tables.place[column][row];
    const Vec4 trans{m_origin[0] + place[0], m_origin[1] + place[1], m_origin[2] + place[2], m_origin[3]};
    TowerCell cell;
    cell.worldToScreen = matrices.worldToScreen;
    cell.local = Matrix::translate(rotated, trans);
    cell.normal = Matrix::multiply(matrices.light, rotated);
    const int32_t count = m_tables.fade[column][row];
    cell.height = m_tables.height[column][row];
    float light = m_brightness[s0][s2];
    light = count == 0 ? light * quotientOrMax(cell.height, 30.0f) : light * (static_cast<float>(count) * 0.0078125f);
    cell.light = light;
    cell.side = light * m_side;
    const int picked = (s1 * (s0 + 5)) / (s2 + 1) + (s1 * (s0 + 4)) / (s2 + 3);
    const float v = picked != 0 ? static_cast<float>(picked) * 0.00390625f : 0.0f;
    cell.low = v;
    cell.high = v + 1.0f;
    return cell;
}

void Towers::draw(int32_t counter, const TowerMatrices& matrices, const Vec4& camera, DrawList& out, const Screen& screen) const {
    const float sine = swing(counter);
    Material m;
    m.source = SourceKind::Texture;
    m.texture = kTowerTexture;
    m.coordinates = CoordinateKind::Projective;
    m.sampling = Sampling::Repeat;
    m.bilinear = true;
    m.blend = BlendOp::AlphaOver;
    m.blendConstant = 128;
    m.depthTest = DepthTest::GreaterEqual;
    m.depthWrite = true;
    m.gouraud = true;
    TowerShape shape = m_shape;
    shape.offsetX = static_cast<float>(screen.cornerX());
    const float widen = static_cast<float>((screen.width - kLayoutWidth) / 2);
    shape.low[0] -= widen;
    shape.high[0] += widen;
    std::vector<Vertex>& triangles = out.scratch();
    for (int c = 0; c < kTowerColumns; ++c)
        for (int r = 0; r < kTowerRows; ++r) {
            const Vec4 d = Matrix::subtract(m_tables.place[c][r], camera);
            const float key = d[1] < 0 ? std::fabs(d[0]) - d[1] : std::fabs(d[0]) + d[1];
            if (!(0 < key) || m_tables.flag[c][r] == 0) continue;
            towerVertices(shape, cell(c, r, sine, matrices), triangles);
        }
    out.cut();
    out.state({"towers", TargetName::Display, PassTopology::Triangles, m, true, processScissor(screen.width)});
    for (size_t i = 0; i + 2 < triangles.size(); i += 3) out.strip(std::span<const Vertex>(triangles).subspan(i, 3));
}


}
