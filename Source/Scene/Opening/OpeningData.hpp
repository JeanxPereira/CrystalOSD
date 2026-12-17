#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "Scene/Math/Matrix.hpp"

namespace scene::opening {

struct TowerFaceData {
    int32_t index = 0;
    std::array<Vec4, 4> position{}, normal{};
};

struct TowerCellData {
    int32_t column = 0, row = 0;
};

struct TowerData {
    std::array<TowerFaceData, 6> faces{};
    std::array<int32_t, 24> signs{};
    Vec4 origin{}, rotation{};
    std::array<Vec4, 4> light{};
    Vec4 low{}, high{};
    std::array<float, 11> constants{};
    std::string emptyName;
    std::array<float, 14> sways{}, heights{};
    std::array<std::array<TowerCellData, 6>, 21> cells{};
    std::array<std::array<Vec4, 9>, 14> source{};
};

struct CubeData {
    std::array<float, 7> constants{};
    std::array<std::array<float, 3>, 5> places{};
};

struct OpeningData {
    TowerData towers;
    CubeData cubes;
};

}
