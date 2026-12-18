#include "App/Options.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>

#include "Assets/Resources.hpp"

namespace app {

namespace {

std::optional<Picture> parsePicture(const std::string& text) {
    if (text == "4:3") return Picture::Tv4x3;
    if (text == "640x448") return Picture::Square640x448;
    if (text == "16:9") return Picture::Wide16x9;
    if (text == "fill") return Picture::Fill;
    return std::nullopt;
}

std::optional<Resolution> parseResolution(const std::string& text) {
    if (text == "native") return Resolution::Native;
    if (text == "window") return Resolution::Window;
    if (text == "x2") return Resolution::Double;
    if (text == "x4") return Resolution::Quadruple;
    return std::nullopt;
}

std::optional<std::pair<int, int>> parseWindow(const std::string& text) {
    const size_t cross = text.find('x');
    if (cross == std::string::npos) return std::nullopt;
    int width = 0, height = 0;
    const char* const end = text.data() + text.size();
    const auto [widthEnd, widthError] = std::from_chars(text.data(), text.data() + cross, width);
    const auto [heightEnd, heightError] = std::from_chars(text.data() + cross + 1, end, height);
    if (widthError != std::errc{} || heightError != std::errc{} || widthEnd != text.data() + cross || heightEnd != end) return std::nullopt;
    if (width < 64 || height < 64 || width > 16384 || height > 16384) return std::nullopt;
    return std::make_pair(width, height);
}

}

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
        else if (arg == "--graphics" && more && parseGraphics(argv[i + 1])) options.graphics = parseGraphics(argv[++i]);
        else if (arg == "--text" && more && (std::string(argv[i + 1]) == "console" || std::string(argv[i + 1]) == "vector")) options.vectorText = std::string(argv[++i]) == "vector";
        else if (arg == "--picture" && more && parsePicture(argv[i + 1])) options.picture = *parsePicture(argv[++i]);
        else if (arg == "--resolution" && more && parseResolution(argv[i + 1])) options.resolution = *parseResolution(argv[++i]);
        else if (arg == "--window" && more && parseWindow(argv[i + 1])) options.window = *parseWindow(argv[++i]);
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
        else if (arg == "--golden-shape" && more && (std::string(argv[i + 1]) == "4:3" || std::string(argv[i + 1]) == "16:9")) options.goldenShape = argv[++i];
        else {
            std::fprintf(stderr, "usage: CrystalOSD [--resources dir] [--bios rom.bin] [--soak seconds] [--skip-boot] [--clock] [--browser] [--card1 file.ps2] [--card2 file.ps2] [--pal] [--language N] [--aspect N] [--mute] [--sound console|clean] [--text console|vector] [--graphics console|modern|deep,smooth,supersampled,motion] [--picture 4:3|640x448|16:9|fill] [--resolution native|window|x2|x4] [--window WxH] [--audio-wav out.wav] [--log file] [--trace file.jsonl] [--profile] [--golden record|check file] [--golden-output native|x2-msaa4] [--golden-shape 4:3|16:9] [--golden-route menus|browser] [--golden-compare all|pixels] [--golden-pictures file] [--golden-tolerance channel,pixels] [--validate on|sync] [--shaders dir]\n"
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
        if (!options.graphics) options.graphics = Graphics{};
        options.picture = Picture::Tv4x3;
        options.resolution = Resolution::Native;
        options.boot = true;
        options.browser = false;
        if (!options.goldenBrowser) options.card1.reset();
        options.card2.reset();
    }
    if (options.settings.empty())
        options.settings = options.soak > 0 ? std::filesystem::path("out") / "golden" / "no-settings.json" : assets::userDataDirectory() / "settings.json";
}

}
