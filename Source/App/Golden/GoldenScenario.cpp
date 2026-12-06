#include "App/Golden/GoldenScenario.hpp"

#include <array>

namespace app {
namespace {

constexpr std::array kPresses{
    ScenarioPress{120, PadButton::Down}, ScenarioPress{200, PadButton::Up},
    ScenarioPress{280, PadButton::Triangle}, ScenarioPress{360, PadButton::Down}, ScenarioPress{420, PadButton::Up},
    ScenarioPress{480, PadButton::Circle},
    ScenarioPress{560, PadButton::Down}, ScenarioPress{640, PadButton::Cross},
    ScenarioPress{760, PadButton::Down}, ScenarioPress{820, PadButton::Down}, ScenarioPress{880, PadButton::Up},
    ScenarioPress{940, PadButton::Cross}, ScenarioPress{1040, PadButton::Circle},
    ScenarioPress{1120, PadButton::Square}, ScenarioPress{1220, PadButton::Square},
    ScenarioPress{1320, PadButton::Circle},
};

constexpr std::array kBrowserPresses{
    ScenarioPress{440, PadButton::Cross}, ScenarioPress{700, PadButton::Circle},
    ScenarioPress{780, PadButton::Right}, ScenarioPress{840, PadButton::Cross},
    ScenarioPress{960, PadButton::Right}, ScenarioPress{1020, PadButton::Triangle},
    ScenarioPress{1160, PadButton::Down}, ScenarioPress{1240, PadButton::Circle},
    ScenarioPress{1360, PadButton::Circle}, ScenarioPress{1480, PadButton::Circle},
};

}

std::span<const ScenarioPress> goldenScenario(GoldenRoute route) {
    if (route == GoldenRoute::Browser) return kBrowserPresses;
    return kPresses;
}

uint64_t goldenFrames(GoldenRoute route) { return route == GoldenRoute::Browser ? 1700 : 1440; }

}
