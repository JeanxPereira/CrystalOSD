#pragma once
#include <filesystem>
#include <optional>
#include <set>
#include <string>

#include "App/Debug/DebugPanel.hpp"
#include "App/Golden/Golden.hpp"
#include "App/Golden/Pictures.hpp"

namespace app {

struct Options {
    bool validation = false;
    bool syncValidation = false;
    double soak = 0;
    bool profile = false;
    bool boot = true;
    bool browser = false;
    std::optional<std::filesystem::path> card1, card2;
    std::filesystem::path shaders = CLOCK_SHADERS;
    std::filesystem::path textures;
    std::filesystem::path settings;
    bool settingsGiven = false;
    bool noSave = false;
    bool clockStart = false;
    bool pal = false;
    std::optional<int> language;
    std::optional<int> aspect;
    std::filesystem::path cubeMesh;
    std::filesystem::path mesh;
    std::filesystem::path screenshots = CLOCK_SCREENSHOTS;
    std::filesystem::path font;
    std::filesystem::path program;
    std::filesystem::path resources;
    std::filesystem::path bios;
    bool mute = false;
    std::optional<bool> cleanSound;
    std::optional<bool> vectorText;
    std::optional<Graphics> graphics;
    std::optional<Picture> picture;
    std::optional<Resolution> resolution;
    std::optional<std::pair<int, int>> window;
    std::filesystem::path audioWav;
    std::filesystem::path logFile;
    std::filesystem::path traceFile;
    std::string golden;
    std::filesystem::path goldenFile;
    std::string goldenOutput = "native";
    std::string goldenShape = "4:3";
    bool goldenBrowser = false;
    std::filesystem::path goldenPictures;
    GoldenCompare goldenCompare = GoldenCompare::All;
    PictureTolerance goldenTolerance;
    std::set<std::string> given;

    bool isGolden() const { return !golden.empty(); }
};

// Prints the usage or the reason to stderr and returns nothing when the command line is not valid.
std::optional<Options> parseOptions(int argc, char** argv);
// A golden run ignores the host's settings, language, aspect, sound and cards; the settings file defaults to the soak's or the user's.
void applyOverrides(Options& options);

}
