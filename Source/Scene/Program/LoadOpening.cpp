#include <algorithm>

#include "Scene/Program/Loaders.hpp"

namespace scene {

namespace {

constexpr uint32_t kConstants = 0x0036FA74, kStatics = 0x002B1BE0, kFaces = 0x002B1380, kSigns = 0x002B1B80, kCurves = 0x002B1C10;
constexpr uint32_t kCells = 0x002B0F90, kSource = 0x002B13A0, kEmptyName = 0x003700D0;
constexpr uint32_t kTowerChainAddress = 0x002A4EE0;
constexpr uint32_t kCubeConstants = 0x0036FA50, kCubePlaces = 0x002B0F40;

Vec4 vec(const ProgramImage& program, uint32_t at) { return {program.single(at), program.single(at + 4), program.single(at + 8), program.single(at + 12)}; }

opening::TowerData loadTowers(const ProgramImage& program) {
    opening::TowerData t;
    std::array<uint32_t, 6> faces;
    for (int i = 0; i < 6; ++i) faces[i] = program.word(kFaces + i * 4);
    for (int i = 0; i < 24; ++i) t.signs[i] = program.integer(kSigns + i * 4);
    t.origin = vec(program, kStatics + 0x10);
    t.rotation = vec(program, kStatics + 0x20);
    for (int i = 0; i < 4; ++i) t.light[i] = vec(program, kTowerChainAddress + 0x10 + (8 + i) * 16);
    t.low = vec(program, kTowerChainAddress + 0x10 + 16 * 16);
    t.high = vec(program, kTowerChainAddress + 0x10 + 17 * 16);
    std::array<int, 6> order{0, 1, 2, 3, 4, 5};
    std::ranges::sort(order, {}, [&](int f) { return faces[f]; });
    for (int n = 0; n < 6; ++n) {
        t.faces[n].index = order[n];
        for (int v = 0; v < 4; ++v) {
            t.faces[n].position[v] = vec(program, faces[order[n]] + 0x10 + v * 16);
            t.faces[n].normal[v] = vec(program, faces[order[n]] + 0x50 + v * 16);
        }
    }
    for (int i = 0; i < 11; ++i) t.constants[i] = program.single(kConstants + i * 4);
    t.emptyName = program.string(kEmptyName);
    for (int i = 0; i < 14; ++i) {
        t.sways[i] = program.single(kCurves + i * 4);
        t.heights[i] = program.single(kCurves + 0x38 + i * 4);
    }
    for (uint32_t e = 0; e < 21; ++e)
        for (uint32_t cell = 0; cell < 6; ++cell) {
            t.cells[e][cell].column = program.integer(kCells + e * 0x30 + cell * 8);
            t.cells[e][cell].row = program.integer(kCells + e * 0x30 + cell * 8 + 4);
        }
    for (uint32_t c = 0; c < 14; ++c)
        for (uint32_t r = 0; r < 9; ++r) t.source[c][r] = vec(program, kSource + c * 0x90 + r * 0x10);
    return t;
}

opening::CubeData loadCubes(const ProgramImage& program) {
    opening::CubeData c;
    for (uint32_t i = 0; i < 7; ++i) c.constants[i] = program.single(kCubeConstants + i * 4);
    for (uint32_t n = 0; n < 5; ++n)
        for (uint32_t i = 0; i < 3; ++i) c.places[n][i] = program.single(kCubePlaces + n * 16 + i * 4);
    return c;
}

}

opening::OpeningData loadOpeningData(const ProgramImage& program) {
    return {loadTowers(program), loadCubes(program)};
}

}
