#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "App/Options.hpp"
#include "Assets/Resources.hpp"

namespace app {

// Each group of assets from one place: the decoded set, or a loose file named on the command line.
struct StartupAssets {
    std::filesystem::path folder;
    std::unique_ptr<const assets::AssetSet> decoded;
    bool useTextureFiles = false;
    const assets::Asset* meshAsset = nullptr;
    const assets::Asset* cubeAsset = nullptr;
    std::vector<uint8_t> fontFile, programFile;

    std::string sourceOf(const assets::Asset& asset) const { return "decoded from " + decoded->sourceOf(asset).path; }
};

// The folder of raw OSD resource files: --resources, else "resources" beside the executable (where --bios extracts to).
std::filesystem::path resourceFolder(const Options& options);
// The vector text's font: "fonts/TeXGyreHeros-Regular.otf" beside the executable.
std::filesystem::path vectorFontFile();
// Extracts --bios, decodes the folder and reports each source; nothing when a required asset is missing (the reason is on stderr).
std::optional<StartupAssets> loadStartupAssets(const Options& options);

}
