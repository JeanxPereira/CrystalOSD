#pragma once
#include <array>
#include <cstdint>

#include "Scene/DrawList.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Math/Ramp.hpp"

namespace scene {

constexpr int kOrbCount = 7;
constexpr int kRingLength = 50;

// One ring entry: the orb's screen position relative to the screen centre (x, y) and its depth,
// then its colour as the OSD holds it (0..255 ints, alpha 0x80 = 1).
struct OrbEntry {
    float x = 0, y = 0, z = 0;
    std::array<int32_t, 4> colour{};
};

struct OrbRing {
    int32_t head = 0;
    int32_t count = 0;
    int32_t full = 0;
    std::array<OrbEntry, kRingLength> entries{};
};

// What the orbs carry from frame to frame.
struct OrbState {
    std::array<OrbRing, kOrbCount> rings{};
    Ramp spriteFade{};
    float fraction = 0;
};

// What the orbs read of the rest of the clock at the frame's start.
struct OrbInputs {
    float milliseconds = 0;
    int32_t seconds = 0;
    int32_t minutes = 0;
    int32_t secondHand = 0;
    int32_t hourHand = 0;
    float progress = 0;
    float minuteFactor = 0;
    float fractionEasing = 0;
    float sceneScale = 0;
    std::array<int32_t, 4> colour{};
    int32_t width = 640;
    int32_t height = 224;
    int32_t mode = 0;
    int32_t overlayLevel = 0;
    bool hasEntryData = false;
    int32_t wide = 0;
    std::array<int32_t, kOrbCount> random{};
    std::array<std::array<int32_t, 4>, kOrbCount> colours{};
};

// What one orb carries from its placement to its draw: the depth that sorts it against the rods,
// its place in the clock, and the sprite fade's counter as it stood when the orb was placed.
struct OrbPlacement {
    float depthKey = 0;
    Mat4 local{};
    int32_t fade = 0;
};

// The orbits, the rings, the trails and the sprites.
struct Orbs {
    static Mat4 orbitMatrix(int k, int32_t hourHand, int32_t secondHand, float minuteTurn, float secondsTurn, float factor, float radius);
    static std::array<OrbPlacement, kOrbCount> step(OrbState& state, const OrbInputs& in, const Mat4& view, const Mat4& screen);
    static void draw(DrawList& out, const OrbState& state, const OrbInputs& in, int k, const OrbPlacement& placed);
};

}
