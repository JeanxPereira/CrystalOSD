#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace app {

// The modern picture's parts, each off in the console's picture. deepColour: 16 bits a channel, dithered when shown;
// smoothTextures: textures through their mipmaps, trilinear; supersampled: drawn at twice the size and shown halved;
// smoothMotion: every refresh of the display shows the scene between the last two logic frames.
struct Graphics {
    bool deepColour = false;
    bool smoothTextures = false;
    bool supersampled = false;
    bool smoothMotion = false;

    bool operator==(const Graphics&) const = default;
};

// The debug panel's lasting choices, kept in CrystalOSD.cfg beside the executable as "key = value" lines.
struct PanelConfig {
    int resolution = 0;
    uint32_t samples = 1;
    int shown = 0;
    int picture = 0;
    bool mute = false;
    float volume = 1.0f;
    bool cleanSound = false;
    bool vectorText = false;
    Graphics graphics;

    bool operator==(const PanelConfig&) const = default;
};

// "console" (none), "modern" (all) or the parts named, comma-separated: deep, smooth, supersampled, motion.
std::optional<Graphics> parseGraphics(std::string_view text);
PanelConfig parsePanelConfig(const std::string& text);
std::string formatPanelConfig(const PanelConfig& config);
PanelConfig readPanelConfig(const std::filesystem::path& path);
void writePanelConfig(const std::filesystem::path& path, const PanelConfig& config);

}
