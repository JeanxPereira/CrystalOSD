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
    CHECK(app::formatPanelConfig(defaults) == "resolution = native\nmsaa = off\nshow = display\npicture = 4:3\nmute = off\nvolume = 1\nsound = console\ntext = console\n");

    const app::PanelConfig chosen{2, 4, 1, false, true, 0.4537f, true, true};
    CHECK(app::parsePanelConfig(app::formatPanelConfig(chosen)) == chosen);
    CHECK(app::parsePanelConfig("  msaa=8x \r\n\n# a note\nvolume = 0\n") == (app::PanelConfig{0, 8, 0, true, false, 0.0f, false, false}));

    CHECK(rejects("resolution = x3\n"));
    CHECK(rejects("msaa = 16x\n"));
    CHECK(rejects("volume = 1.5\n"));
    CHECK(rejects("volume = loud\n"));
    CHECK(rejects("volume = nan\n"));
    CHECK(rejects("fullscreen = on\n"));
    CHECK(rejects("mute\n"));
    CHECK(rejects("sound = loud\n"));
    CHECK(app::parsePanelConfig("sound = clean\n").cleanSound);
    CHECK(rejects("text = loud\n"));
    CHECK(app::parsePanelConfig("text = vector\n").vectorText);
    CHECK(!app::parsePanelConfig("sound = clean\n").vectorText);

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
