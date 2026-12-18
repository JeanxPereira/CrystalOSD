#include "App/Host/PanelConfig.hpp"

#include <process.h>

#include <array>
#include <charconv>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace app {

namespace {

constexpr std::array<std::string_view, 4> kResolutions{"native", "window", "x2", "x4"};
constexpr std::array<std::string_view, 4> kMsaa{"off", "2x", "4x", "8x"};
constexpr std::array<uint32_t, 4> kSamples{1, 2, 4, 8};
constexpr std::array<std::string_view, 3> kShown{"display", "refraction", "work"};
constexpr std::array<std::string_view, 4> kPictures{"4:3", "640x448", "16:9", "fill"};
constexpr std::array<std::string_view, 2> kSwitches{"off", "on"};
constexpr std::array<std::string_view, 2> kSounds{"console", "clean"};
constexpr std::array<std::string_view, 2> kTexts{"console", "vector"};
constexpr std::array<std::string_view, 2> kColours{"console", "deep"};
constexpr std::array<std::string_view, 2> kFilters{"console", "smooth"};
constexpr std::array<std::string_view, 2> kEdges{"console", "supersampled"};
constexpr std::array<std::string_view, 2> kMotions{"console", "smooth"};

std::string_view trim(std::string_view text) {
    const size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

template <size_t N>
int pick(const std::array<std::string_view, N>& names, std::string_view value, std::string_view key, int line) {
    for (size_t i = 0; i < N; ++i)
        if (names[i] == value) return int(i);
    throw std::runtime_error(std::format("CrystalOSD.cfg: line {}: {} = {} is not one of the known values", line, key, value));
}

}

std::optional<Graphics> parseGraphics(std::string_view text) {
    if (text == "console") return Graphics{};
    if (text == "modern") return Graphics{true, true, true, true};
    if (text.empty() || text.back() == ',') return std::nullopt;
    Graphics graphics;
    while (!text.empty()) {
        const size_t comma = text.find(',');
        const std::string_view part = text.substr(0, comma);
        if (part == "deep") graphics.deepColour = true;
        else if (part == "smooth") graphics.smoothTextures = true;
        else if (part == "supersampled") graphics.supersampled = true;
        else if (part == "motion") graphics.smoothMotion = true;
        else return std::nullopt;
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
    }
    return graphics;
}

PanelConfig parsePanelConfig(const std::string& text) {
    PanelConfig config;
    std::istringstream in(text);
    std::string raw;
    for (int line = 1; std::getline(in, raw); ++line) {
        const std::string_view entry = trim(raw);
        if (entry.empty() || entry.front() == '#') continue;
        const size_t equals = entry.find('=');
        if (equals == std::string_view::npos) throw std::runtime_error(std::format("CrystalOSD.cfg: line {}: no '='", line));
        const std::string_view key = trim(entry.substr(0, equals));
        const std::string_view value = trim(entry.substr(equals + 1));
        if (key == "resolution") config.resolution = pick(kResolutions, value, key, line);
        else if (key == "msaa") config.samples = kSamples[pick(kMsaa, value, key, line)];
        else if (key == "show") config.shown = pick(kShown, value, key, line);
        else if (key == "picture") config.picture = pick(kPictures, value, key, line);
        else if (key == "mute") config.mute = pick(kSwitches, value, key, line) == 1;
        else if (key == "sound") config.cleanSound = pick(kSounds, value, key, line) == 1;
        else if (key == "text") config.vectorText = pick(kTexts, value, key, line) == 1;
        else if (key == "colour") config.graphics.deepColour = pick(kColours, value, key, line) == 1;
        else if (key == "textures") config.graphics.smoothTextures = pick(kFilters, value, key, line) == 1;
        else if (key == "edges") config.graphics.supersampled = pick(kEdges, value, key, line) == 1;
        else if (key == "motion") config.graphics.smoothMotion = pick(kMotions, value, key, line) == 1;
        else if (key == "volume") {
            float volume = 0;
            const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), volume);
            if (error != std::errc{} || end != value.data() + value.size() || !(volume >= 0.0f && volume <= 1.0f))
                throw std::runtime_error(std::format("CrystalOSD.cfg: line {}: volume = {} is not a number from 0 to 1", line, value));
            config.volume = volume;
        } else {
            throw std::runtime_error(std::format("CrystalOSD.cfg: line {}: unknown key {}", line, key));
        }
    }
    return config;
}

std::string formatPanelConfig(const PanelConfig& config) {
    size_t msaa = 0;
    for (size_t i = 0; i < kSamples.size(); ++i)
        if (kSamples[i] == config.samples) msaa = i;
    return std::format("resolution = {}\nmsaa = {}\nshow = {}\npicture = {}\nmute = {}\nvolume = {}\nsound = {}\ntext = {}\ncolour = {}\ntextures = {}\nedges = {}\nmotion = {}\n", kResolutions.at(size_t(config.resolution)), kMsaa[msaa],
                       kShown.at(size_t(config.shown)), kPictures.at(size_t(config.picture)), kSwitches[config.mute ? 1 : 0], config.volume, kSounds[config.cleanSound ? 1 : 0], kTexts[config.vectorText ? 1 : 0],
                       kColours[config.graphics.deepColour ? 1 : 0], kFilters[config.graphics.smoothTextures ? 1 : 0],
                       kEdges[config.graphics.supersampled ? 1 : 0], kMotions[config.graphics.smoothMotion ? 1 : 0]);
}

PanelConfig readPanelConfig(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::exists(path, error)) return {};
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("CrystalOSD.cfg: cannot read " + path.string());
    std::ostringstream text;
    text << in.rdbuf();
    return parsePanelConfig(text.str());
}

void writePanelConfig(const std::filesystem::path& path, const PanelConfig& config) {
    std::filesystem::path temporary = path;
    temporary += "." + std::to_string(_getpid()) + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << formatPanelConfig(config);
        out.flush();
        if (!out.good()) {
            out.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw std::runtime_error("CrystalOSD.cfg: cannot write " + temporary.string());
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error("CrystalOSD.cfg: cannot replace " + path.string() + ": " + error.message());
    }
}

}
