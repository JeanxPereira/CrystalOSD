#pragma once
#include <SDL3/SDL.h>

#include <functional>
#include <string>
#include <vector>

#include "App/Debug/DebugPanel.hpp"
#include "App/Host/Input.hpp"
#include "App/Options.hpp"

namespace app {

struct SoakStep {
    double at;
    std::function<void()> act;
};

// What a soak step reaches: the pad, the panel, the window, the screenshot request and the Clock Adjustment expectation.
struct SoakTargets {
    PadReader& reader;
    PanelState& panel;
    SDL_Window* window;
    std::string& screenshotName;
    bool& adjustExpected;
};

// The timed steps of a --soak run for its route (boot, Browser, menus, or the clock alone), sorted by time.
std::vector<SoakStep> buildSoakScript(const Options& options, const SoakTargets& targets);

}
