#include "App/SoakScript.hpp"

#include <algorithm>

namespace app {

std::vector<SoakStep> buildSoakScript(const Options& options, const SoakTargets& targets) {
    std::vector<SoakStep> script;
    PadReader& reader = targets.reader;
    PanelState& panel = targets.panel;
    SDL_Window* window = targets.window;
    std::string& screenshotName = targets.screenshotName;
    bool& adjustExpected = targets.adjustExpected;
    const auto resize = [&](int w, int h) { return [=] { SDL_SetWindowSize(window, w, h); }; };
    const auto set = [&](Resolution r, uint32_t samples) { return [&panel, r, samples] { panel.resolution = r; panel.samples = samples; }; };
    const auto shot = [&](std::string name) { return [&screenshotName, name] { screenshotName = name; }; };
    const auto press = [&](double at, PadButton button) {
        const uint32_t bit = bitOf(button);
        script.push_back({at, [&reader, bit] { reader.down(0, bit); }});
        script.push_back({at + 0.1, [&reader, bit] { reader.up(0, bit); }});
    };
    if (options.soak > 0 && options.boot) {
        script.push_back({2.0, shot("boot-opening")});
        script.push_back({9.0, shot("boot-clock")});
        press(10.0, PadButton::Square);
        script.push_back({12.5, shot("boot-after-square")});
        press(13.0, PadButton::Down);
        press(14.0, PadButton::Cross);
        script.push_back({17.0, shot("boot-menu-next")});
        for (double at = 25.0; at < options.soak - 1.0; at += 10.0) script.push_back({at, shot("boot-t" + std::to_string(int(at)))});
    } else if (options.soak > 0 && options.browser) {
        script.push_back({1.0, shot("browser-dialog")});
        press(2.0, PadButton::Circle);
        script.push_back({3.0, shot("browser-root")});
        if (options.card1) {
            press(3.3, PadButton::Right);
            press(3.6, PadButton::Cross);
            script.push_back({4.4, shot("browser-card")});
            press(4.6, PadButton::Right);
            script.push_back({5.2, shot("browser-card-right")});
            press(5.5, PadButton::Triangle);
            script.push_back({5.75, shot("browser-detail-ramp")});
            script.push_back({7.0, shot("browser-detail")});
            press(7.5, PadButton::Down);
            script.push_back({8.5, shot("browser-detail-down")});
            press(9.0, PadButton::Circle);
            script.push_back({11.0, shot("browser-detail-closed")});
        } else {
            press(4.0, PadButton::Circle);
        }
    } else if (options.soak > 0 && !options.clockStart) {
        script.push_back({1.5, shot("main-menu")});
        press(2.0, PadButton::Down);
        press(3.5, PadButton::Up);
        press(5.0, PadButton::Up);
        press(6.5, PadButton::Triangle);
        press(7.0, PadButton::Down);
        press(7.25, PadButton::Up);
        script.push_back({7.5, shot("version")});
        press(7.7, PadButton::Circle);
        press(8.0, PadButton::Up);
        press(10.0, PadButton::Down);
        press(11.5, PadButton::Cross);
        script.push_back({17.0, shot("configuration")});
        press(18.0, PadButton::Cross);
        press(19.5, PadButton::Up);
        press(21.0, PadButton::Cross);
        script.push_back({22.0, [&] { adjustExpected = true; }});
        press(23.0, PadButton::Cross);
        press(24.0, PadButton::Up);
        press(25.0, PadButton::Circle);
        for (double at : {26.0, 27.0, 28.0}) press(at, PadButton::Down);
        press(30.0, PadButton::Cross);
        script.push_back({32.0, shot("entry")});
        press(33.0, PadButton::Right);
        press(34.5, PadButton::Circle);
        press(36.0, PadButton::Cross);
        press(38.0, PadButton::Cross);
        press(40.0, PadButton::Square);
        script.push_back({44.0, shot("clock-alone")});
        script.push_back({45.0, resize(800, 600)});
        script.push_back({46.0, set(Resolution::Window, 4)});
        press(48.0, PadButton::Square);
        script.push_back({50.0, [window] { SDL_MinimizeWindow(window); }});
        script.push_back({51.0, [window] { SDL_RestoreWindow(window); }});
        script.push_back({52.0, set(Resolution::Quadruple, 4)});
        press(54.0, PadButton::Circle);
        script.push_back({55.0, set(Resolution::Native, 1)});
        script.push_back({56.0, resize(1280, 896)});
    } else if (options.soak > 0) {
        script = {
            {8.0, shot("native")},
            {9.0, resize(800, 600)},
            {10.0, set(Resolution::Window, 4)},
            {12.0, shot("window")},
            {13.0, [window] { SDL_MinimizeWindow(window); }},
            {15.0, [window] { SDL_RestoreWindow(window); }},
            {17.0, set(Resolution::Double, 8)},
            {20.0, set(Resolution::Quadruple, 4)},
            {22.0, shot("x4")},
            {23.0, [&] { panel.paused = true; }},
            {24.0, [&] { panel.step = true; }},
            {24.5, [&] { panel.step = true; }},
            {25.0, [&] { panel.step = true; }},
            {26.0, [&] { panel.paused = false; }},
            {27.0, [&] { panel.shown = scene::TargetName::RefractionSource; }},
            {29.0, [&] { panel.shown = scene::TargetName::Work; }},
            {31.0, [&] { panel.shown = scene::TargetName::Display; }},
            {32.0, resize(1600, 1000)},
            {34.0, set(Resolution::Native, 2)},
            {36.0, [&] { panel.time[0] = 23; panel.time[1] = 59; panel.time[2] = 50; panel.setTime = true; }},
            {38.0, set(Resolution::Window, 1)},
            {40.0, [&] { panel.picture = Picture::Square640x448; }},
            {42.0, resize(1280, 896)},
            {44.0, [&] { panel.picture = Picture::Tv4x3; }},
            {46.0, set(Resolution::Double, 4)},
            {47.0, [&] { panel.picture = Picture::Wide16x9; }},
            {48.0, [&] { panel.picture = Picture::Fill; }},
            {49.0, [&] { panel.localTime = true; }},
            {51.0, [window] { SDL_MinimizeWindow(window); }},
            {52.0, [window] { SDL_RestoreWindow(window); }},
            {53.0, set(Resolution::Window, 8)},
            {55.0, resize(700, 900)},
            {57.0, set(Resolution::Native, 1)},
            {58.0, resize(1280, 896)},
            {59.0, [&] { panel.picture = Picture::Tv4x3; }},
        };
    }
    std::stable_sort(script.begin(), script.end(), [](const SoakStep& l, const SoakStep& r) { return l.at < r.at; });
    return script;
}

}
