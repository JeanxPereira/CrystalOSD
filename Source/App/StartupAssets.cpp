#include "App/StartupAssets.hpp"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <exception>

#include "Assets/ClockTextures.hpp"
#include "Assets/Program.hpp"
#include "Core/Log.hpp"

namespace app {

namespace {

std::vector<uint8_t> fileOrEmpty(const std::filesystem::path& path) {
    std::error_code error;
    return std::filesystem::is_regular_file(path, error) ? assets::readFile(path) : std::vector<uint8_t>{};
}

}

std::filesystem::path resourceFolder(const Options& options) {
    if (!options.resources.empty()) return options.resources;
    const char* base = SDL_GetBasePath();
    return (base ? std::filesystem::path(base) : std::filesystem::current_path()) / "resources";
}

std::filesystem::path vectorFontFile() {
    const char* base = SDL_GetBasePath();
    return (base ? std::filesystem::path(base) : std::filesystem::current_path()) / "fonts" / "TeXGyreHeros-Regular.otf";
}

std::optional<StartupAssets> loadStartupAssets(const Options& options) {
    StartupAssets result;
    const std::filesystem::path folder = resourceFolder(options);
    result.folder = folder;
    if (!options.bios.empty()) {
        try {
            std::string names;
            for (const std::string& name : assets::extractBios(options.bios, folder)) names += " " + name;
            std::printf("bios: %s gives%s, in %s\n", options.bios.string().c_str(), names.c_str(), folder.string().c_str());
        } catch (const std::exception& error) {
            core::log(core::Level::Error, core::Subsystem::Assets, "bios: {}", error.what());
        }
    }
    try {
        const auto begin = std::chrono::steady_clock::now();
        if (!assets::folderSources(folder).empty()) {
            result.decoded = std::make_unique<const assets::AssetSet>(assets::decodeFolder(folder));
            std::printf("assets: %zu decoded from %s in %.1f ms\n", result.decoded->assets.size(), folder.string().c_str(),
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
        }
    } catch (const std::exception& error) {
        core::log(core::Level::Error, core::Subsystem::Assets, "load: {}", error.what());
    }
    if (!result.decoded) std::printf("assets: no resource files in %s\n", folder.string().c_str());
    const assets::AssetSet* decoded = result.decoded.get();

    result.useTextureFiles = options.given.contains("--textures");
    const std::string textureSource = result.useTextureFiles ? "PNG files in " + options.textures.string() : decoded && decoded->find("TEXCFLOW") ? result.sourceOf(*decoded->find("TEXCFLOW")) : std::string("none");
    result.meshAsset = decoded && !options.given.contains("--mesh") ? decoded->find("RODMESH") : nullptr;
    result.cubeAsset = decoded && !options.given.contains("--cube-mesh") ? decoded->find("CUBEMESH") : nullptr;
    const std::string meshSource = result.meshAsset ? result.sourceOf(*result.meshAsset) : options.mesh.string();
    const assets::Asset* fontAsset = decoded ? decoded->find("FNTOSD") : nullptr;
    const assets::Asset* programAsset = decoded ? decoded->find("PROGRAM") : nullptr;
    const bool fontLoose = options.given.contains("--font");
    const bool programLoose = options.given.contains("--program");
    result.fontFile = fontLoose ? fileOrEmpty(options.font) : fontAsset ? fontAsset->data : std::vector<uint8_t>{};
    result.programFile = programLoose ? fileOrEmpty(options.program) : programAsset ? programAsset->data : std::vector<uint8_t>{};
    if (programLoose && !result.programFile.empty()) {
        bool known = false;
        try {
            known = assets::isHddOsd110U(assets::ElfImage(result.programFile));
        } catch (const std::exception&) {
        }
        if (!known) {
            std::fprintf(stderr, "text: %s is not HDD OSD 1.10U's hddosd.elf: not read\n", options.program.string().c_str());
            result.programFile.clear();
        }
    }
    const std::string textSource = result.fontFile.empty() || result.programFile.empty()
                                       ? std::string("none (no FNTOSD or no HDD OSD 1.10U hddosd.elf)")
                                       : (fontLoose ? options.font.string() : result.sourceOf(*fontAsset)) + " and " + (programLoose ? options.program.string() : result.sourceOf(*programAsset));
    std::printf("textures: %s\nmesh: %s\ntext: %s\n", textureSource.c_str(), meshSource.c_str(), textSource.c_str());
    std::vector<std::string> missing;
    if (!result.useTextureFiles && !(decoded && decoded->find("TEXCFLOW"))) missing.push_back("the clock textures");
    if (!result.meshAsset && options.mesh.empty()) missing.push_back("the rod mesh");
    if (!result.cubeAsset && options.cubeMesh.empty()) missing.push_back("the cube mesh");
    if (result.programFile.empty()) missing.push_back("the program hddosd.elf (HDD OSD 1.10U)");
    if (!(decoded && decoded->find(assets::kOpeningTextures[0].name))) missing.push_back("the opening textures");
    if (!missing.empty()) {
        std::string list;
        for (const std::string& what : missing) list += (list.empty() ? "" : ", ") + what;
        std::fprintf(stderr, "missing: %s.\nGive the console's files: --bios rom.bin (a PS2 BIOS image) or --resources dir (a folder with TEXIMAGE, FNTOSD, SNDIMAGE and hddosd.elf),\n"
                             "or put those files in %s.\n", list.c_str(), folder.string().c_str());
        return std::nullopt;
    }
    return result;
}

}
