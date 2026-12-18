#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace app {

// The debug panel's lasting choices, kept in CrystalOSD.cfg beside the executable as "key = value" lines.
struct PanelConfig {
    int resolution = 0;
    uint32_t samples = 1;
    int shown = 0;
    bool tvAspect = true;
    bool mute = false;
    float volume = 1.0f;
    bool cleanSound = false;
    bool vectorText = false;

    bool operator==(const PanelConfig&) const = default;
};

PanelConfig parsePanelConfig(const std::string& text);
std::string formatPanelConfig(const PanelConfig& config);
PanelConfig readPanelConfig(const std::filesystem::path& path);
void writePanelConfig(const std::filesystem::path& path, const PanelConfig& config);

}
