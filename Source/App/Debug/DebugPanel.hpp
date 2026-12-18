#pragma once
#include <cstdint>
#include <string>

#include "App/Host/PanelConfig.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Menus/MenuTypes.hpp"

namespace app {

enum class Resolution { Native, Window, Double, Quadruple };

enum class Picture { Tv4x3, Square640x448, Wide16x9, Fill };

// What the panel edits; the frame loop reads it and clears the one-shot requests.
struct PanelState {
    Resolution resolution = Resolution::Native;
    uint32_t samples = 1;
    bool paused = false;
    bool step = false;
    Picture picture = Picture::Tv4x3;
    scene::TargetName shown = scene::TargetName::Display;
    int time[3] = {12, 0, 0};
    bool setTime = false;
    bool localTime = false;
    bool screenshot = false;
    bool restartOpening = false;
    bool skipOpening = false;
    bool mute = false;
    float volume = 1.0f;
    bool cleanSound = false;
    bool vectorText = false;
    Graphics graphics;
};

// What the panel shows.
struct PanelInfo {
    uint32_t outputWidth = 0, outputHeight = 0;
    uint32_t sampleCounts = 1;
    bool deepColour = false;
    uint64_t logicFrames = 0;
    float framesPerSecond = 0;
    uint32_t validationErrors = 0;
    std::string clock;
    std::string lastScreenshot;
    std::string screen, handOff, phase, lastError;
    int32_t counter = 0, stage = 0;
    float cameraZ = 0;
    size_t sounds = 0;
    bool audioAvailable = false;
    std::string audio;
    scene::PadWords pad;
};

void drawPanel(PanelState& state, const PanelInfo& info);
PanelConfig lastingOf(const PanelState& state);
void restore(PanelState& state, const PanelConfig& config, uint32_t sampleCounts);

}  // namespace app
