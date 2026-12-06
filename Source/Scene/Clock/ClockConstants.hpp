#pragma once
#include <array>
#include <cstdint>

#include "Scene/Clock/ClockState.hpp"
#include "Scene/Clock/FrameHead.hpp"
#include "Scene/Clock/Orbs.hpp"

namespace scene {

// What stays constant for the clock's life: the tube and orb constants, the orb colours, the clear colours and
// the screen size.
// The display clear: the clock writes `clearColour` into the clear of
// display environment 1 only; a frame drawn to buffer 0 is cleared with environment 0's own colour, set when
// the buffers were set up (`firstDisplayClear`).
struct ClockConstants {
    TubeConstants tube;
    float minuteFactor = 0, fractionEasing = 0;
    Colour orbColour{}, clearColour{}, firstDisplayClear{};
    std::array<int32_t, kOrbCount> orbRandom{};
    std::array<Colour, kOrbCount> orbColours{};
    bool hasEntryData = false;
    int32_t wide = 0;
    int32_t width = 640, height = 224;
};

}
