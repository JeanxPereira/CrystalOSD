#include "Scene/Browser/Transition.hpp"

#include "Scene/Opening/Vu0.hpp"

namespace scene::browser {

namespace {

constexpr int32_t kFull = 26, kFullPal = 21;
constexpr int32_t kRamp = 13, kRampPal = 10;
constexpr int32_t kEaseRotation = 16, kEasePosition = 24;
constexpr int32_t kModeSlide = 1;
constexpr int32_t kWideNear = 0x27, kWideNearPal = 0x1f;
constexpr int32_t kNarrowNear = 0x20, kNarrowNearPal = 0x1a;
constexpr int32_t kNarrowDivide = 6, kNarrowDividePal = 5;
constexpr int32_t kControlFocus = 2;
constexpr int32_t kAppearCap = 16, kAppearCapPal = 14;
constexpr float kAppearStep = 0.0625f;

template <class A>
float whole(int32_t v) { return A::cut(static_cast<double>(v)); }

// HDD OSD 0x24DA40 and 0x24DB60: one step of the ease of a lane toward its target over n frames (n below 1 counts as 1).
template <class A>
float easeLane(float current, float target, int32_t n) {
    const int32_t m = n > 0 ? n : 1;
    return A::sub(target, A::div(A::mul(A::sub(target, current), whole<A>(m - 1)), whole<A>(m)));
}

}

// HDD OSD 0x2554B8 and 0x2555F8: the page at rest, the rotation target and its eased copy (0x36FE84, 0, 0, 1), the position
// target and its eased copy (0, 0x36FE8C, the page's depth, 1); the matrix is the page tick's of those.
template <class A>
void Transition<A>::enter(PageMotion& page, const TransitionConstants& k, float depth) {
    page.targetRotation = {k.entryAngle, 0.0f, 0.0f, 1.0f};
    page.easedRotation = page.targetRotation;
    page.targetPosition = {0.0f, k.entryY, depth, 1.0f};
    page.easedPosition = page.targetPosition;
    tick(page);
}

// HDD OSD 0x2528D8 with 0x2544F8: the rotation target is the page's rotation, the position target is (-x * 0x36FE34, -y, 0, 1) of the
// leaving item's vector, mode 1 over 16 and 18 frames; the eased vectors restart at the page's rotation and position.
template <class A>
void Transition<A>::leaveTarget(PageMotion& page, float itemX, float itemY, const TransitionConstants& k) {
    page.targetRotation = page.rotation;
    page.targetPosition = {A::mul(-itemX, k.leaveScale), -itemY, 0.0f, 1.0f};
    page.mode = kModeSlide;
    page.rotationFrames = kEaseRotation;
    page.positionFrames = 0x12;
    page.easedRotation = page.rotation;
    page.easedPosition = page.position;
}

// HDD OSD 0x252A80: the rotation (0x36FE3C, 0, 0, 1) and the position of minus the cursor's cell, z 0, mode 1 over 16 and 18 frames.
template <class A>
void Transition<A>::slideStart(PageMotion& page, float cellX, float cellY, const TransitionConstants& k) {
    page.easedRotation = {k.slideAngle, 0.0f, 0.0f, 1.0f};
    page.easedPosition[0] = -cellX;
    page.easedPosition[1] = -cellY;
    page.easedPosition[2] = 0.0f;
    page.mode = kModeSlide;
    page.rotationFrames = kEaseRotation;
    page.positionFrames = 0x12;
}

// HDD OSD 0x254578 with the slide words 0: mode 1 eases the rotation over the record's +0x118 frames and the position over +0x11C, mode 0
// over 16 and 24, any other mode keeps them; the page record is the rotation and position, the matrix TransMatrix(RotMatrix(I, rot), pos).
template <class A>
void Transition<A>::tick(PageMotion& page) {
    if (page.mode == 0 || page.mode == kModeSlide) {
        const int32_t rotation = page.mode == kModeSlide ? page.rotationFrames : kEaseRotation;
        const int32_t position = page.mode == kModeSlide ? page.positionFrames : kEasePosition;
        for (int32_t i = 0; i < 3; ++i) {
            page.easedRotation[static_cast<size_t>(i)] = easeLane<A>(page.easedRotation[static_cast<size_t>(i)], page.targetRotation[static_cast<size_t>(i)], rotation);
            page.easedPosition[static_cast<size_t>(i)] = easeLane<A>(page.easedPosition[static_cast<size_t>(i)], page.targetPosition[static_cast<size_t>(i)], position);
        }
    }
    const Vec4& e = page.easedRotation;
    const Vec4& d = page.easedPosition;
    page.rotation = {A::sub(e[0], 0.0f), e[1], A::add(e[2], 0.0f), page.rotation[3]};
    page.position = {d[0], A::add(d[1], 0.0f), A::sub(d[2], 0.0f), page.position[3]};
    using V = opening::Vu0<A>;
    page.matrix = V::transMatrix(V::rotMatrix(V::unitMatrix(), page.rotation), page.position);
}

// HDD OSD 0x252EE8 and 0x253018: the kinds 0, 1, 10, 11 and the negative ones take the first setter, the cards and the kinds from 12 the second.
template <class A>
bool Transition<A>::leaveSetterA(int32_t kind) {
    return static_cast<uint32_t>(kind - 2) >= 8u && kind < 12;
}

template <class A>
static void arm(ItemMotion& item, const std::array<float, 3>& base, const std::array<float, 3>& target) {
    item.active = true;
    item.base = base;
    for (size_t i = 0; i < 3; ++i) item.delta[i] = A::sub(target[i], base[i]);
    item.counter = 0;
}

// HDD OSD 0x252DD8: from the item's angles, the second angle raised by 0x36FE40.
template <class A>
void Transition<A>::setA(ItemMotion& item, const TransitionConstants& k) {
    const std::array<float, 3> base = item.angles;
    arm<A>(item, base, {base[0], A::add(base[1], k.lift), base[2]});
}

// HDD OSD 0x252E50: from the item's angles to (0x36FE44, 0x36FE48, 0) for an item left of the centre, (0x36FE4C, 0x36FE50, 0) otherwise.
template <class A>
void Transition<A>::setB(ItemMotion& item, float x, const TransitionConstants& k) {
    const std::array<float, 3> base = item.angles;
    const bool negative = x < 0.0f;
    arm<A>(item, base, {negative ? k.leftTurn[0] : k.rightTurn[0], negative ? k.leftTurn[1] : k.rightTurn[1], 0.0f});
}

// HDD OSD 0x252F10: from (0x36FE54, 0x36FE58, 0) to (0x36FE54, 0, 0).
template <class A>
void Transition<A>::setC(ItemMotion& item, const TransitionConstants& k) {
    arm<A>(item, {k.returnRest[0], k.returnRest[1], 0.0f}, {k.returnRest[0], 0.0f, 0.0f});
}

// HDD OSD 0x252F80: from (0x36FE60, 0x36FE5C, 0) for an item left of the centre, (0x36FE64, 0x36FE68, 0) otherwise, to (0x36FE5C, 0, 0).
template <class A>
void Transition<A>::setD(ItemMotion& item, float x, const TransitionConstants& k) {
    const bool negative = x < 0.0f;
    const std::array<float, 3> base = negative ? std::array<float, 3>{k.returnLeftX, k.returnSpin, 0.0f} : std::array<float, 3>{k.returnRight[0], k.returnRight[1], 0.0f};
    arm<A>(item, base, {k.returnSpin, 0.0f, 0.0f});
}

template <class A>
void Transition<A>::leave(ItemMotion& item, float x, int32_t kind, const TransitionConstants& k) {
    if (leaveSetterA(kind)) setA(item, k);
    else setB(item, x, k);
}

template <class A>
void Transition<A>::restore(ItemMotion& item, float x, int32_t kind, const TransitionConstants& k) {
    if (leaveSetterA(kind)) setC(item, k);
    else setD(item, x, k);
}

// HDD OSD 0x257860 with 0x2577A8: an item with the flag 0x400 takes base + delta * (n / 26) (PAL 21) with n the counter after adding 1 and
// drops the flag at n = 26; any other item has the angles (0x36FEA4, 0, 0).
template <class A>
void Transition<A>::pose(ItemMotion& item, bool pal, float itemAngle) {
    if (!item.active) {
        item.angles = {itemAngle, 0.0f, 0.0f};
        return;
    }
    const int32_t full = pal ? kFullPal : kFull;
    ++item.counter;
    const float t = A::div(whole<A>(item.counter), whole<A>(full));
    for (size_t i = 0; i < 3; ++i) item.angles[i] = A::add(item.base[i], A::mul(item.delta[i], t));
    if (item.counter == full) item.active = false;
}

// HDD OSD 0x257860 below the full page-in: the Cross leave scales the cursor item by (0x27 - c) / 13 (PAL (0x1f - c) / 10) for the
// kinds 1, 2..9 and from 12, by (0x20 - c) / 6 (PAL (0x1a - c) / 5) for the others, except with the control word 2; the return into the
// root scales the cursor item the same way by the kind of the page left; the Circle leave scales every item by (c - 13) / 13 (PAL (c - 10) / 10), 0 when negative.
template <class A>
float Transition<A>::scale(const TransitionView& view, bool cursorItem) {
    float f20 = 1.0f;
    const int32_t full = view.pal ? kFullPal : kFull;
    if (view.pageIn >= full) return f20;
    const auto cursorFactor = [&](int32_t kind) {
        const bool wide = static_cast<uint32_t>(kind - 2) < 8u || kind == 1 || kind >= 12;
        if (wide) return A::div(A::mul(f20, whole<A>((view.pal ? kWideNearPal : kWideNear) - view.pageIn)), whole<A>(view.pal ? 10 : 13));
        return A::div(A::mul(f20, whole<A>((view.pal ? kNarrowNearPal : kNarrowNear) - view.pageIn)), whole<A>(view.pal ? kNarrowDividePal : kNarrowDivide));
    };
    if (view.step < 0 && view.crossed) {
        if (cursorItem && view.control != kControlFocus) f20 = cursorFactor(view.kindNew);
    } else if (!view.crossed) {
        if (view.step >= 0) {
            if (cursorItem) f20 = cursorFactor(view.kindOld);
        } else {
            const int32_t k = view.pal ? kRampPal : kRamp;
            const float ratio = A::div(whole<A>(view.pageIn - k), whole<A>(k));
            f20 = ratio < 0.0f ? A::mul(f20, 0.0f) : A::mul(f20, ratio);
        }
    }
    return f20;
}

// HDD OSD 0x257860: the appear counter (record +0xAC) below its cap of 16 (PAL 14) scales by counter * 0.0625 (PAL counter / 14).
template <class A>
float Transition<A>::appear(float scale, int32_t counter, bool pal) {
    if (counter == (pal ? kAppearCapPal : kAppearCap)) return scale;
    return pal ? A::mul(scale, A::div(whole<A>(counter), 14.0f)) : A::mul(scale, A::mul(whole<A>(counter), kAppearStep));
}

#ifndef SCENE_NATIVE_ONLY
template struct Transition<EeArithmetic>;
#endif
template struct Transition<NativeArithmetic>;

}
