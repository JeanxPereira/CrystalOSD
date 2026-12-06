#pragma once
#include <cstdint>
#include <span>

#include "App/Host/Input.hpp"

namespace app {

struct ScenarioPress {
    uint64_t afterClock;
    PadButton button;
};

enum class GoldenRoute { Menus, Browser };

std::span<const ScenarioPress> goldenScenario(GoldenRoute route);
uint64_t goldenFrames(GoldenRoute route);

}
