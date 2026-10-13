#pragma once

#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Math/Ramp.hpp"

namespace app {
enum class Screen { MainMenu, OpeningConfiguration, Configuration, InsideEntry, ClosingConfiguration, HidingMenu, ClockAlone, ShowingMenu, Version };
Screen screenOf(const scene::MenusState& menus, const scene::Ramp& menuRamp);
const char* screenName(Screen screen);
}
