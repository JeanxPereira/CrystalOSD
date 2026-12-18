#include "App/Options.hpp"

#include <cstdio>
#include <cstdlib>

#include "Assets/Resources.hpp"

namespace app {

std::optional<Options> parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool more = i + 1 < argc;
        options.given.insert(arg);
        if (arg == "--skip-boot") options.boot = false;
        else if (arg == "--validate" && more) {
            const std::string mode = argv[++i];
            if (mode == "on" || mode == "sync") {
                options.validation = true;
                options.syncValidation = mode == "sync";
            } else {
                std::fprintf(stderr, "--validate: unknown mode %s (on, sync)\n", mode.c_str());
                return std::nullopt;
            }
        }
        else if (arg == "--soak" && more) options.soak = std::atof(argv[++i]);
        else if (arg == "--shaders" && more) options.shaders = argv[++i];
        else if (arg == "--textures" && more) options.textures = argv[++i];
        else if (arg == "--settings" && more) options.settings = argv[++i], options.settingsGiven = true;
        else if (arg == "--no-save") options.noSave = true;
        else if (arg == "--clock") options.clockStart = true, options.boot = false;
        else if (arg == "--browser") options.browser = true, options.boot = false;
        else if (arg == "--card1" && more) options.card1 = std::filesystem::path(argv[++i]);
        else if (arg == "--card2" && more) options.card2 = std::filesystem::path(argv[++i]);
        else if (arg == "--pal") options.pal = true;
        else if (arg == "--language" && more) options.language = std::atoi(argv[++i]);
        else if (arg == "--aspect" && more) options.aspect = std::atoi(argv[++i]);
        else if (arg == "--cube-mesh" && more) options.cubeMesh = argv[++i];
        else if (arg == "--mesh" && more) options.mesh = argv[++i];
        else if (arg == "--screenshots" && more) options.screenshots = argv[++i];
        else if (arg == "--font" && more) options.font = argv[++i];
        else if (arg == "--program" && more) options.program = argv[++i];
        else if (arg == "--resources" && more) options.resources = argv[++i];
        else if (arg == "--bios" && more) options.bios = argv[++i];
        else if (arg == "--mute") options.mute = true;
        else if (arg == "--sound" && more && (std::string(argv[i + 1]) == "console" || std::string(argv[i + 1]) == "clean")) options.cleanSound = std::string(argv[++i]) == "clean";
        else if (arg == "--text" && more && (std::string(argv[i + 1]) == "console" || std::string(argv[i + 1]) == "vector")) options.vectorText = std::string(argv[++i]) == "vector";
        else if (arg == "--audio-wav" && more) options.audioWav = argv[++i];
        else if (arg == "--log" && more) options.logFile = argv[++i];
        else if (arg == "--profile") options.profile = true;
        else if (arg == "--trace" && more) options.traceFile = argv[++i];
        else if (arg == "--golden" && i + 2 < argc && (std::string(argv[i + 1]) == "record" || std::string(argv[i + 1]) == "check")) options.golden = argv[i + 1], options.goldenFile = argv[i + 2], i += 2;
        else if (arg == "--golden-route" && more && (std::string(argv[i + 1]) == "menus" || std::string(argv[i + 1]) == "browser")) options.goldenBrowser = std::string(argv[++i]) == "browser";
        else if (arg == "--golden-pictures" && more) options.goldenPictures = argv[++i];
        else if (arg == "--golden-compare" && more && (std::string(argv[i + 1]) == "all" || std::string(argv[i + 1]) == "pixels")) options.goldenCompare = std::string(argv[++i]) == "pixels" ? GoldenCompare::Pixels : GoldenCompare::All;
        else if (arg == "--golden-tolerance" && more && parseTolerance(argv[i + 1])) options.goldenTolerance = *parseTolerance(argv[++i]);
        else if (arg == "--golden-output" && more && (std::string(argv[i + 1]) == "native" || std::string(argv[i + 1]) == "x2-msaa4")) options.goldenOutput = argv[++i];
        else {
            std::fprintf(stderr, "usage: CrystalOSD [--resources dir] [--bios rom.bin] [--soak seconds] [--skip-boot] [--clock] [--browser] [--card1 file.ps2] [--card2 file.ps2] [--pal] [--language N] [--aspect N] [--mute] [--sound console|clean] [--text console|vector] [--audio-wav out.wav] [--log file] [--trace file.jsonl] [--profile] [--golden record|check file] [--golden-output native|x2-msaa4] [--golden-route menus|browser] [--golden-compare all|pixels] [--golden-pictures file] [--golden-tolerance channel,pixels] [--validate on|sync] [--shaders dir]\n"
                                 "                    [--settings settings.json] [--no-save] [--screenshots dir] [--textures dir] [--mesh rod-mesh.json] [--cube-mesh cube-mesh.json] [--font FNTOSD] [--program hddosd.elf]\n");
            return std::nullopt;
        }
    }
    return options;
}

void applyOverrides(Options& options) {
    if (options.isGolden()) {
        options.settings = std::filesystem::path("out") / "golden" / "no-settings.json";
        options.language.reset();
        options.aspect.reset();
        options.mute = true;
        options.cleanSound = false;
        options.vectorText = false;
        options.boot = true;
        options.browser = false;
        if (!options.goldenBrowser) options.card1.reset();
        options.card2.reset();
    }
    if (options.settings.empty())
        options.settings = options.soak > 0 ? std::filesystem::path("out") / "golden" / "no-settings.json" : assets::userDataDirectory() / "settings.json";
}

}
