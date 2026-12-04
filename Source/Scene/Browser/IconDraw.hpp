#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "Scene/Browser/IconSlots.hpp"
#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::browser {

constexpr int32_t kIconModeCard = 3;
constexpr int32_t kIconModeSave = -1;
constexpr int32_t kIconModeSpin = 0;
constexpr int32_t kIconModeDrop = 1;
constexpr int32_t kIconModeDropLarge = 12;
constexpr uint32_t kIconFlagLight = 0x4000;
constexpr int32_t kIconFlagUpdate = 0x4, kIconFlagFrozen = 0x8;
constexpr int32_t kIconFlagsHeader = 0x6;
constexpr int32_t kIconVuQuads = 28;
constexpr int32_t kIconVuB = 0, kIconVuA = 4, kIconVuColours = 8, kIconVuDirections = 12, kIconVuP = 16, kIconVuWeights = 20;

struct IconItem {
    std::array<float, 3> angles{};
    std::array<float, 3> position{};
    float scale = 1.0f;
    int32_t flags = 0;
    int32_t stamp = 0;
    int32_t mode = 0;
    int32_t slot = 0;
    int32_t index = 0;
    int32_t counter = 0;
};

struct IconRoot {
    Mat4 page = Matrix<EeArithmetic>::identity();
    float z = 200.0f;
};

struct IconGlobals {
    int32_t scaleOffset = 0;
    int32_t scaleState = 5;
    int32_t stampBase = 0;
    int32_t stampSpan = 0;
    int32_t pageState = 0;
};

struct IconCamera {
    Vec4 position{0, 0, 0, 1};
    std::array<float, 3> angles{};
    float distance = 1024.0f;
    bool pal = false;
};

struct IconLightTables {
    std::array<std::array<Vec4, 3>, 2> directions{};
    std::array<std::array<Vec4, 3>, 2> colours{};
    std::array<Vec4, 2> ambient{};
};

struct IconLights {
    Mat4 colour = Matrix<EeArithmetic>::identity();
    Mat4 normal = Matrix<EeArithmetic>::identity();
};

struct IconWorld {
    Mat4 world{};
    Mat4 local{};
    std::array<float, 4> angles{};
    Vec4 position{};
    float scale = 1.0f;
    std::optional<int32_t> lightArgument;
    bool near = false;
};

struct IconHeaderPage {
    int32_t pageIn = 0;
    int32_t pageStep = 1;
    bool pal = false;
};

struct IconHeaderGate {
    int32_t device = 0;
    int32_t count = 0;
    int32_t view = 0;
    int32_t other = 0;
    bool pal = false;
};

struct IconKick {
    bool kicked = false;
    bool culled = false;
    std::array<Vec4, kIconVuQuads> vu{};
};

int32_t iconLightStep(int32_t n);
int64_t iconNextFrameCounter(int64_t counter);
bool iconHeaderSkipped(const IconHeaderGate& gate);
float iconHeaderY(int32_t mode);

template <class A>
struct IconDraw {
    static float wrapAngle(float x);
    static Mat4 viewProjection(const IconCamera& camera);
    static IconWorld itemWorld(IconItem& item, const IconRoot& root, const IconGlobals& globals);
    static IconWorld headerWorld(IconItem& item, float rootZ, const IconGlobals& globals);
    static void headerUpdate(IconItem& item, const IconHeaderPage& page);
    static Mat4 headerView(int32_t mode, bool aspectOne, bool pal, const Mat4& vp);
    static IconLights rowLights(int32_t a0, const IconLightTables& tables);
    static IconLights itemLights(int32_t argument, const IconLightTables& tables);
    static IconBox box(std::span<const int16_t> positions);
    static std::array<std::array<int32_t, 4>, kIconBoxCorners> corners(const IconBox& box, const Mat4& world, const Mat4& vp);
    static bool culled(const IconBox& box, const Mat4& world, const Mat4& vp);
    static void weights(IconSlots::Slot& slot, int32_t counter, int32_t stamp);
    static IconWorld place(IconItem& item, const Mat4& page, float z, const IconGlobals& globals, const Mat4& base, bool spin);
    static IconKick draw(IconSlots& slots, int32_t slot, const Mat4& world, const Mat4& vp, int32_t counter, int32_t stamp, const IconLights& lights);
};

extern template struct IconDraw<EeArithmetic>;
extern template struct IconDraw<NativeArithmetic>;

}
