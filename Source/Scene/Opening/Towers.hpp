#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Scene/DrawList.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Opening/OpeningData.hpp"
#include "Scene/Opening/TowerVertices.hpp"
#include "Scene/Opening/Types.hpp"

namespace scene::opening {

constexpr int kTowerColumns = 14, kTowerRows = 9;

// The scratch block's matrices (0x70000060: +0x00 the base, +0xC0 world-to-screen, +0x200 the light matrix).
struct TowerMatrices {
    Mat4 base{}, worldToScreen{}, light{};
};

// The tables OpeningInitTowersFog leaves, [column][row].
struct TowerTables {
    std::array<std::array<int32_t, kTowerRows>, kTowerColumns> flag{}, fade{};
    std::array<std::array<float, kTowerRows>, kTowerColumns> sway{}, tall{}, height{};
    std::array<std::array<Vec4, kTowerRows>, kTowerColumns> place{};
};

// tables and the towers' shape (HDD OSD 1.10U).
class Towers {
public:
    // OpeningInitTowersFog 0x00221D30: the cells from the play history, the heights and places, the fade counts;
    // func_00220D60: the 20 x 20 brightness table.
    Towers(const History& history, const TowerData& data);

    const TowerTables& tables() const { return m_tables; }
    const std::array<std::array<float, 20>, 20>& brightness() const { return m_brightness; }
    // func_002214F8's sine: sinf(((counter % 360) - 180) x degree).
    float swing(int32_t counter) const;
    // func_002214F8: one pass over the grid, column by column, row by row, no sorting. The towers' triangles are
    // appended to `out` as one pass.
    void draw(int32_t counter, const TowerMatrices& matrices, const Vec4& camera, DrawList& out, const Screen& screen = {}) const;
    // What func_002214F8 sets for one cell.
    TowerCell cell(int32_t column, int32_t row, float sine, const TowerMatrices& matrices) const;
    const TowerShape& shape() const { return m_shape; }

private:
    TowerTables m_tables;
    std::array<std::array<float, 20>, 20> m_brightness{};
    TowerShape m_shape;
    Vec4 m_origin{}, m_rotation{};
    float m_degree = 0, m_quarter = 0, m_side = 0;
};

}
