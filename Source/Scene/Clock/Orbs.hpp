#pragma once
#include <array>
#include <cstdint>

#include "Scene/DrawList.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Math/Ramp.hpp"

namespace scene {

struct ClockState;
struct ClockConstants;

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
    static std::array<OrbPlacement, kOrbCount> step(OrbState& state, ClockState& clock, const ClockConstants& constants, const Mat4& view, const Mat4& screen);
    static void draw(DrawList& out, const OrbState& state, const ClockConstants& constants, int k, const OrbPlacement& placed);
};

}
