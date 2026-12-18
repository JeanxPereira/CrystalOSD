#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "../Check.hpp"
#include "App/Host/PanelConfig.hpp"

namespace {

bool rejects(const std::string& text) {
    try {
        app::parsePanelConfig(text);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}

int main() {
    const app::PanelConfig defaults;
    CHECK(app::parsePanelConfig("") == defaults);
    CHECK(app::formatPanelConfig(defaults) == "resolution = native\nmsaa = off\nshow = display\npicture = 4:3\nmute = off\nvolume = 1\nsound = console\ntext = console\ncolour = console\ntextures = console\nedges = console\nmotion = console\n");

    const app::PanelConfig chosen{2, 4, 1, 3, true, 0.4537f, true, true, {true, true, true, true}};
    CHECK(app::parsePanelConfig(app::formatPanelConfig(chosen)) == chosen);
    CHECK(app::parsePanelConfig("  msaa=8x \r\n\n# a note\nvolume = 0\n") == (app::PanelConfig{0, 8, 0, 0, false, 0.0f, false, false}));

    CHECK(rejects("resolution = x3\n"));
    CHECK(rejects("msaa = 16x\n"));
    CHECK(rejects("volume = 1.5\n"));
    CHECK(rejects("volume = loud\n"));
    CHECK(rejects("volume = nan\n"));
    CHECK(rejects("fullscreen = on\n"));
    CHECK(rejects("mute\n"));
    CHECK(app::parsePanelConfig("picture = 4:3\n").picture == 0);
    CHECK(app::parsePanelConfig("picture = 640x448\n").picture == 1);
    CHECK(app::parsePanelConfig("picture = 16:9\n").picture == 2);
    CHECK(app::parsePanelConfig("picture = fill\n").picture == 3);
    CHECK(app::formatPanelConfig(app::parsePanelConfig("picture = 16:9\n")).find("picture = 16:9\n") != std::string::npos);
    CHECK(app::parsePanelConfig("resolution = window\nmsaa = 4x\nshow = work\npicture = 640x448\nmute = on\nvolume = 0.5\n") == (app::PanelConfig{1, 4, 2, 1, true, 0.5f, false, false}));
    CHECK(rejects("picture = 21:9\n"));
    CHECK(rejects("sound = loud\n"));
    CHECK(app::parsePanelConfig("sound = clean\n").cleanSound);
    CHECK(rejects("text = loud\n"));
    CHECK(app::parsePanelConfig("text = vector\n").vectorText);
    CHECK(!app::parsePanelConfig("sound = clean\n").vectorText);
    CHECK(rejects("colour = rich\n"));
    CHECK(app::parsePanelConfig("colour = deep\n").graphics.deepColour);
    CHECK(!app::parsePanelConfig("text = vector\n").graphics.deepColour);
    CHECK(rejects("textures = sharp\n"));
    CHECK(app::parsePanelConfig("textures = smooth\n").graphics.smoothTextures);
    CHECK(rejects("edges = soft\n"));
    CHECK(app::parsePanelConfig("edges = supersampled\n").graphics.supersampled);
    CHECK(app::parseGraphics("console") == app::Graphics{});
    CHECK(app::parseGraphics("modern") == (app::Graphics{true, true, true, true}));
    CHECK(app::parseGraphics("motion") == (app::Graphics{false, false, false, true}));
    CHECK(app::parsePanelConfig("motion = smooth\n").graphics.smoothMotion);
    CHECK(rejects("motion = fast\n"));
    CHECK(app::parseGraphics("motion,deep") == (app::Graphics{true, false, false, true}));
    CHECK(!app::parseGraphics("deep,"));
    CHECK(!app::parseGraphics("shiny"));

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "PanelConfigTest";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::filesystem::path path = folder / "CrystalOSD.cfg";
    CHECK(app::readPanelConfig(path) == defaults);
    app::writePanelConfig(path, chosen);
    CHECK(app::readPanelConfig(path) == chosen);
    app::writePanelConfig(path, defaults);
    CHECK(app::readPanelConfig(path) == defaults);
    for (const auto& entry : std::filesystem::directory_iterator(folder)) CHECK(entry.path().extension() != ".tmp");
    std::filesystem::remove_all(folder);

    std::printf("PanelConfigTest: defaults, round trip, rejections, file\n");
    return 0;
}
