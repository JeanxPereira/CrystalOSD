#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "Scene/Clock/ClockState.hpp"
#include "Scene/Clock/FrameHead.hpp"
#include "Scene/Clock/Orbs.hpp"
#include "Scene/Clock/Rods.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Math/Ramp.hpp"

namespace scene::cold {

struct CameraData {
    Rect fade;
    float proportionPal = 0, proportionNtsc = 0;
};

struct ZoneRow {
    int32_t offset = 0;
    int32_t city = 0;
};

struct TimeData {
    std::vector<ZoneRow> zones;
    float frameRateNtsc = 0;
};

struct StateData {
    std::array<float, 3> logicConstants{};
    std::array<Colour, 6> cycleBase{};
    std::array<Colour, 3> cycleAccent{};
    std::array<Colour, 4> colours{};
    std::array<int32_t, 5> counters{};
    float easedProgress = 0, easedFraction = 0;
    std::array<RodState, 12> rods{};
    float progressTarget = 0;
    Colour accentFrame{}, currentTarget{};
    std::array<int32_t, 3> appearance{};
    Colour colourOthers{}, colourCurrent{};
};

struct VersionRecordData {
    int32_t title = 0, count = 0, shown = 0;
};

struct AdjustFieldData {
    int32_t item = 0, lowest = 0, highest = 0;
};

struct CubeListData {
    float pulse = 0;
    std::array<int32_t, 5> words{};
};

struct StartData {
    float scaleTarget = 0, scaleFactor = 0;
    Vec4 position{}, direction{}, up{}, rotation{};
    float zmax = 0, cameraFactor = 0;
    std::array<int32_t, 3> greys{};
    RingRecord ring;
    Rect tint, blur, copy, bars, column;
    RodRecord rodTemplate;
    Colour clearColour{};
    TubeConstants tube;
    std::array<float, 2> orbConstants{};
    Colour orbColour{};
    std::array<Colour, kOrbCount> orbColours{};
    Ramp dialogClosing, firstRun;
    int32_t panel7 = 0, panel8On = 0, panel8 = 0;
    VersionRecordData versionRecord;
    std::string browserVersion;
    int32_t entryActive = 0;
    std::array<float, 4> listConstants{};
    std::array<AdjustFieldData, 6> adjustFields{};
    int32_t configGate = 0;
    std::array<int32_t, 3> listFade{};
    CubeListData cubeList;
    std::array<Colour, 3> cubeColours{};
    RodRecord cubeRecord;
    std::array<float, 6> cubeConstants{};
    std::array<float, 2> centreFactors{};
    float zmaxScreen = 0;
    Colour layerClear{};
    Rect added, half, chain;
};

struct ColdData {
    CameraData camera;
    TimeData time;
    StateData state;
    StartData start;
};

}
