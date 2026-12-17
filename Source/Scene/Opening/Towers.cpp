#include "Scene/Opening/Towers.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "Scene/Math/Numeric.hpp"
#include "Scene/Opening/Flat.hpp"
#include "Scene/Opening/Vu0.hpp"

namespace scene::opening {

namespace {

constexpr uint32_t kConstants = 0x0036FA74, kStatics = 0x002B1BE0, kFaces = 0x002B1380, kSigns = 0x002B1B80, kCurves = 0x002B1C10;
constexpr uint32_t kCells = 0x002B0F90, kSource = 0x002B13A0, kEmptyName = 0x003700D0;
constexpr uint32_t kTowerChainAddress = 0x002A4EE0;
constexpr int32_t kTowerTexture = 6;

std::string nameOf(const HistoryEntry& entry) {
    size_t n = 0;
    while (n < entry.name.size() && entry.name[n] != 0) ++n;
    return std::string(entry.name.data(), n);
}

}

Towers::Towers(const History& history, const ProgramImage& program) {
    std::array<uint32_t, 6> faces;
    std::array<int32_t, 24> signs;
    for (int i = 0; i < 6; ++i) faces[i] = program.word(kFaces + i * 4);
    for (int i = 0; i < 24; ++i) signs[i] = program.integer(kSigns + i * 4);
    for (int i = 0; i < 4; ++i) {
        m_origin[i] = program.single(kStatics + 0x10 + i * 4);
        m_rotation[i] = program.single(kStatics + 0x20 + i * 4);
    }
    const auto vec = [&](uint32_t at) { return Vec4{program.single(at), program.single(at + 4), program.single(at + 8), program.single(at + 12)}; };
    for (int i = 0; i < 4; ++i) m_shape.light[i] = vec(kTowerChainAddress + 0x10 + (8 + i) * 16);
    m_shape.low = vec(kTowerChainAddress + 0x10 + 16 * 16);
    m_shape.high = vec(kTowerChainAddress + 0x10 + 17 * 16);
    std::array<int, 6> order{0, 1, 2, 3, 4, 5};
    std::ranges::sort(order, {}, [&](int f) { return faces[f]; });
    for (int n = 0; n < 6; ++n) {
        m_shape.top[n] = order[n] == 0;
        for (int v = 0; v < 4; ++v) {
            m_shape.position[n][v] = vec(faces[order[n]] + 0x10 + v * 16);
            m_shape.normal[n][v] = vec(faces[order[n]] + 0x50 + v * 16);
            m_shape.signs[n * 4 + v] = signs[order[n] * 4 + v];
        }
    }
    const auto k = [&](int i) { return program.single(kConstants + i * 4); };
    m_side = k(6);
    m_degree = k(7);
    m_quarter = k(8);
    const float shift = k(10);
    const std::string empty = program.string(kEmptyName);

    float sways[14], heights[14];
    for (int i = 0; i < 14; ++i) {
        sways[i] = program.single(kCurves + i * 4);
        heights[i] = program.single(kCurves + 0x38 + i * 4);
    }
    TowerTables& t = m_tables;
    for (size_t e = 0; e < history.size(); ++e) {
        const HistoryEntry& entry = history[e];
        if (nameOf(entry) == empty) continue;
        for (int cell = 0; cell < 6; ++cell) {
            const int32_t column = program.integer(kCells + static_cast<uint32_t>(e) * 0x30 + cell * 8);
            const int32_t row = program.integer(kCells + static_cast<uint32_t>(e) * 0x30 + cell * 8 + 4);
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
            const uint32_t at = kSource + c * 0x90 + r * 0x10;
            const Vec4 s{program.single(at), program.single(at + 4), program.single(at + 8), program.single(at + 12)};
            Vec4 p{static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(s[0]) + shift)) * 4), static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(s[1]) - 6.5)) * 4),
                   static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(s[2]) + 4)) * 12)) + 150), s[3]};
            float h = static_cast<float>(static_cast<double>(t.tall[c][r]) * 30);
            if (h < 3) h = 3;
            const float factor = t.sway[c][r];
            p[2] = static_cast<float>(static_cast<double>(p[2]) + static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(factor) * 30)) - h));
            if (1 <= factor) {
                t.sway[c][r] = 1;
                t.fade[c][r] = 0;
            } else {
                t.fade[c][r] = toInt(static_cast<float>(static_cast<double>(static_cast<float>(1.0 - static_cast<double>(factor))) * 128));
            }
            t.place[c][r] = p;
            t.height[c][r] = h;
        }

    const float radius2 = k(0), step = k(1), base = k(2), a = k(3), b = k(4), scale = k(5);
    const auto f = [](double x) { return static_cast<float>(x); };
    const float R = std::sqrt(std::fabs(radius2));
    for (int i = 0; i < 20; ++i) {
        const int s6 = 2 * i - 20;
        const float row = f(static_cast<double>(f(static_cast<double>(s6) * step)) * 0.5);
        for (int j = 0; j < 20; ++j) {
            const int s4 = 2 * j - 20;
            const float y = f(static_cast<double>(row) + base);
            const float dy = f(0.0 - y);
            const float x = f(static_cast<double>(f(static_cast<double>(f(static_cast<double>(s4) * step)) * 0.5)) + base);
            const float dx = f(static_cast<double>(a) - x);
            float d = std::sqrt(std::fabs(f(static_cast<double>(f(static_cast<double>(dx) * dx)) + f(static_cast<double>(dy) * dy))));
            d = f(static_cast<double>(d) + d);
            float first = quotientOrMax(f(static_cast<double>(f(static_cast<double>(R) - d)) * 255), R);
            first = first < 32 ? 32.0f : 255 < first ? 255.0f : first;
            const float y2 = f(static_cast<double>(f(static_cast<double>(f(static_cast<double>(s6) * step)) * 0.5)) + base);
            const float x2 = f(static_cast<double>(f(static_cast<double>(f(static_cast<double>(s4) * step)) * 0.5)) + base);
            const float ey = f(static_cast<double>(step) - y2), ex = f(static_cast<double>(b) - x2);
            const float d2 = f(static_cast<double>(std::sqrt(std::fabs(f(static_cast<double>(f(static_cast<double>(ex) * ex)) + f(static_cast<double>(ey) * ey))))) * 4);
            const float second = f(static_cast<double>(quotientOrMax(f(static_cast<double>(f(static_cast<double>(R) - d2)) * 255), R)) * 0.5);
            float total = second < 32 ? f(static_cast<double>(first) + 32) : 255 < second ? f(static_cast<double>(first) + 255) : f(static_cast<double>(first) + second);
            const int wobble = (((j + i) * j / (i + 1)) % 11 - 5) * 10;
            total = f(static_cast<double>(f(static_cast<double>(total) * scale)) - wobble);
            m_brightness[j][i] = total < 32 ? 32.0f : 220 < total ? 220.0f : total;
        }
    }
}

float Towers::swing(int32_t counter) const {
    const float angle = static_cast<float>(static_cast<double>((counter % 360) - 180) * m_degree);
    return std::sin(angle);
}

TowerCell Towers::cell(int32_t column, int32_t row, float sine, const TowerMatrices& matrices) const {
    const auto f = [](double x) { return static_cast<float>(x); };
    const int s0 = column + 3, s2 = row + 6, s5 = row + 7, s1 = s0 + s2;
    const int turn = (s1 * s0 / s5) % 4;
    const float swingAngle = f(static_cast<double>(f(static_cast<double>(sine) * 10)) * m_degree);
    const float turned = f(static_cast<double>(turn) * m_quarter);
    const float twist = m_tables.sway[column][row] != 1 ? f(static_cast<double>(swingAngle) + turned) : turned;
    const Vec4 rot{f(static_cast<double>(m_rotation[0]) + 0), f(static_cast<double>(m_rotation[1]) + 0), f(static_cast<double>(m_rotation[2]) + twist),
                   f(static_cast<double>(m_rotation[3]) + 0)};
    const Mat4 rotated = Vu0::rotMatrix(matrices.base, rot);
    const Vec4& place = m_tables.place[column][row];
    const Vec4 trans{f(static_cast<double>(m_origin[0]) + place[0]), f(static_cast<double>(m_origin[1]) + place[1]), f(static_cast<double>(m_origin[2]) + place[2]),
                     f(static_cast<double>(m_origin[3]) + 0)};
    TowerCell cell;
    cell.worldToScreen = matrices.worldToScreen;
    cell.local = Vu0::transMatrix(rotated, trans);
    cell.normal = Vu0::mulMatrix(matrices.light, rotated);
    const int32_t count = m_tables.fade[column][row];
    cell.height = m_tables.height[column][row];
    float light = m_brightness[s0][s2];
    light = count == 0 ? f(static_cast<double>(light) * quotientOrMax(cell.height, 30.0f)) : f(static_cast<double>(light) * f(static_cast<double>(count) * 0.0078125));
    cell.light = light;
    cell.side = f(static_cast<double>(light) * m_side);
    const int picked = (s1 * (s0 + 5)) / (s2 + 1) + (s1 * (s0 + 4)) / (s2 + 3);
    const float v = picked != 0 ? f(static_cast<double>(picked) * 0.00390625) : 0.0f;
    cell.low = f(static_cast<double>(v) + 0);
    cell.high = f(static_cast<double>(v) + 1);
    return cell;
}

void Towers::draw(int32_t counter, const TowerMatrices& matrices, const Vec4& camera, DrawList& out) const {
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
    std::vector<Vertex>& triangles = out.scratch();
    for (int c = 0; c < kTowerColumns; ++c)
        for (int r = 0; r < kTowerRows; ++r) {
            const Vec4 d = Vu0::subVector(m_tables.place[c][r], camera);
            const float key = d[1] < 0 ? static_cast<float>(std::fabs(static_cast<double>(d[0])) - d[1]) : static_cast<float>(std::fabs(static_cast<double>(d[0])) + d[1]);
            if (!(0 < key) || m_tables.flag[c][r] == 0) continue;
            towerVertices(m_shape, cell(c, r, sine, matrices), triangles);
        }
    out.cut();
    out.state({"towers", TargetName::Display, PassTopology::Triangles, m, true, kProcessScissor});
    for (size_t i = 0; i + 2 < triangles.size(); i += 3) out.strip(std::span<const Vertex>(triangles).subspan(i, 3));
}


}
