#include "Scene/Cold/ColdState.hpp"

#include "Scene/Math/Numeric.hpp"

namespace scene {

namespace {

constexpr int32_t kRods = 12;

}

uint32_t advanceRand(uint32_t state, uint32_t calls) {
    for (uint32_t i = 0; i < calls; ++i) state = state * 0x41C64E6Du + 12345u;
    return state;
}

std::array<int32_t, kOrbCount> randAngles(uint32_t& state) {
    std::array<int32_t, kOrbCount> out{};
    for (int32_t& angle : out) {
        state = state * 0x41C64E6Du + 12345u;
        angle = static_cast<int32_t>((state & 0x7FFFFFFFu) % 65536u);
    }
    return out;
}

ColdStateOut coldState(const cold::StateData& data, const ColdLengths& lengths, const ClockTime& time, uint32_t randState) {
    ClockState clock;
    clock.time = time;
    clock.logicConstants = {data.logicConstants[0], data.logicConstants[1], data.logicConstants[2]};
    clock.cycleTables.base = data.cycleBase;
    clock.cycleTables.accent = data.cycleAccent;
    clock.colours = {data.colours[0], data.colours[1], data.colours[2], data.colours[3]};
    clock.cycleCounters = {{data.counters[0], data.counters[1]}, {data.counters[2], data.counters[3]}, data.counters[4]};
    clock.eased.progress = data.easedProgress;
    clock.eased.fraction = data.easedFraction;
    clock.state.rods = data.rods;
    clock.state.progressTarget = data.progressTarget;
    clock.state.accentFrame = data.accentFrame;
    clock.state.currentTarget = data.currentTarget;
    clock.appearance = {lengths.one, data.appearance[0], data.appearance[1], data.appearance[2]};

    clock.state.accent = data.colourCurrent;
    clock.state.fourth = data.colourCurrent;
    const float hours = ClockLogic::hours(time), seconds = ClockLogic::seconds(time);
    const int32_t current = toInt(hours) % kRods;
    const uint32_t turn = (static_cast<uint32_t>(current) << 16) / kRods;
    const int32_t secondsTurn = toInt(seconds * 65536.0f / 60.0f);
    clock.state.currentRod = current;
    clock.state.rodAngle = static_cast<int16_t>(turn);
    clock.state.secondsAngle = static_cast<int16_t>(secondsTurn);
    clock.eased.secondHand = static_cast<int16_t>(secondsTurn);
    clock.eased.hourHand = static_cast<int16_t>(toInt(hours * 65536.0f / 12.0f));

    ClockLogic::angles(clock);
    ClockLogic::colours(clock);
    for (int32_t i = 0; i < kRods; ++i) {
        clock.state.rods[i].appearance = 0;
        clock.state.rods[i].progress = 0;
        clock.state.rods[i].base = i == current ? data.colourCurrent : data.colourOthers;
    }

    ColdStateOut out;
    out.rods = clock.state;
    out.eased = clock.eased;
    out.colours = clock.colours;
    out.cycle = clock.cycleCounters;
    out.cycleTables = clock.cycleTables;
    out.logicConstants = clock.logicConstants;
    out.appearance = clock.appearance;
    out.randState = randState;
    out.orbRandom = randAngles(out.randState);
    out.spriteFade = lengths.spriteFade;
    return out;
}


}
