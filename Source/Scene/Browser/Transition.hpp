#pragma once
#include <array>
#include <cstdint>

#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::browser {

struct TransitionConstants {
    float leaveScale = 0;
    float slideAngle = 0;
    float lift = 0;
    std::array<float, 2> leftTurn{}, rightTurn{};
    std::array<float, 2> returnRest{};
    float returnSpin = 0;
    float returnLeftX = 0;
    std::array<float, 2> returnRight{};
    float entryAngle = 0;
    float entryY = 0;
    float itemAngle = 0;
};

struct PageMotion {
    Vec4 position{0, 0, 0, 1}, rotation{0, 0, 0, 1};
    Vec4 targetPosition{0, 0, 0, 1}, targetRotation{0, 0, 0, 1};
    Vec4 easedPosition{0, 0, 0, 1}, easedRotation{0, 0, 0, 1};
    Mat4 matrix = Matrix<EeArithmetic>::identity();
    int32_t mode = 0;
    int32_t rotationFrames = 16, positionFrames = 18;
};

struct ItemMotion {
    std::array<float, 3> angles{};
    std::array<float, 3> base{}, delta{};
    int32_t counter = 0;
    bool active = false;
};

struct TransitionView {
    int32_t pageIn = 0;
    int32_t step = 1;
    bool crossed = true;
    int32_t kindNew = 0;
    int32_t kindOld = 0;
    int32_t control = 0;
    bool pal = false;
};

template <class A>
struct Transition {
    static void enter(PageMotion& page, const TransitionConstants& k, float depth);
    static void leaveTarget(PageMotion& page, float itemX, float itemY, const TransitionConstants& k);
    static void slideStart(PageMotion& page, float cellX, float cellY, const TransitionConstants& k);
    static void tick(PageMotion& page);

    static bool leaveSetterA(int32_t kind);
    static void setA(ItemMotion& item, const TransitionConstants& k);
    static void setB(ItemMotion& item, float x, const TransitionConstants& k);
    static void setC(ItemMotion& item, const TransitionConstants& k);
    static void setD(ItemMotion& item, float x, const TransitionConstants& k);
    static void leave(ItemMotion& item, float x, int32_t kind, const TransitionConstants& k);
    static void restore(ItemMotion& item, float x, int32_t kind, const TransitionConstants& k);
    static void pose(ItemMotion& item, bool pal, float itemAngle);
    static float scale(const TransitionView& view, bool cursorItem);
    static float appear(float scale, int32_t counter, bool pal);
};

extern template struct Transition<EeArithmetic>;
extern template struct Transition<NativeArithmetic>;

}
