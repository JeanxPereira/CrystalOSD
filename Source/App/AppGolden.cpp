#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "App/App.hpp"
#include "App/Debug/Png.hpp"
#include "App/Golden/Golden.hpp"
#include "App/Golden/GoldenScenario.hpp"
#include "App/Golden/Pictures.hpp"
#include "App/NativeFrames.hpp"

namespace app {

void App::runGolden() {
    m_renderer->configure(m_options.goldenOutput == "x2-msaa4" ? render::NativeOutput{1280, 896, 4} : render::NativeOutput{640, 448, 1});
    std::optional<GoldenWriter> writer;
    std::optional<GoldenChecker> checker;
    const bool pictures = !m_options.goldenPictures.empty();
    if (m_options.golden == "record") writer.emplace(m_options.goldenFile);
    else checker.emplace(m_options.goldenFile, pictures ? GoldenCompare::Pictures : m_options.goldenCompare);
    std::optional<PictureWriter> pictureWriter;
    std::optional<PictureReader> pictureReader;
    if (pictures && writer) pictureWriter.emplace(m_options.goldenPictures, m_renderer->output().width, m_renderer->output().height);
    if (pictures && checker) pictureReader.emplace(m_options.goldenPictures);
    PictureDifference widest;
    uint64_t unequal = 0;
    std::vector<uint8_t> wanted;
    const GoldenRoute route = m_options.goldenBrowser ? GoldenRoute::Browser : GoldenRoute::Menus;
    const std::span<const ScenarioPress> presses = goldenScenario(route);
    bool reachedClock = false;
    uint64_t clockFrames = 0;
    constexpr uint64_t kGoldenCap = 4000;
    bool identical = true;
    while (clockFrames < goldenFrames(route)) {
        if (m_logicFrames >= kGoldenCap) {
            identical = false;
            std::printf("golden: DIFFERENT - the boot never reached the clock in %llu frames\n", static_cast<unsigned long long>(kGoldenCap));
            break;
        }
        for (const ScenarioPress& press : presses) {
            if (press.afterClock == clockFrames) m_reader.down(0, bitOf(press.button));
            if (press.afterClock + 6 == clockFrames) m_reader.up(0, bitOf(press.button));
        }
        produce();
        if (m_font && m_frame.textureSet != scene::TextureSet::Opening) m_renderer->setGlyphCache(*m_font, m_frame);
        m_renderer->draw(m_frame);
        GoldenLine line;
        line.frame = m_logicFrames;
        line.phase = m_chain ? m_chain->name() : "clock";
        line.screen = m_visited.empty() ? "" : m_visited.back();
        line.scene = hashFrame(m_frame);
        const std::vector<uint8_t> pixels = m_renderer->readTarget(scene::TargetName::Display);
        line.pixels = hashBytes(pixels);
        if (m_audio) {
            const std::vector<int16_t>& samples = m_audio->lastFrame();
            line.sound = hashBytes({reinterpret_cast<const uint8_t*>(samples.data()), samples.size() * sizeof(int16_t)});
        }
        if (pictureWriter) pictureWriter->add(pixels);
        if (pictureReader) {
            const PictureDifference difference = pictureReader->next(wanted) ? comparePictures(wanted, pixels, m_options.goldenTolerance.channel) : PictureDifference{255, pixels.size() / 4};
            widest.worst = std::max(widest.worst, difference.worst);
            widest.over = std::max(widest.over, difference.over);
            if (difference.worst != 0) ++unequal;
            if (!m_options.goldenTolerance.accepts(difference)) {
                std::printf("frame %llu (%s): the picture is off by up to %u in %llu pixels beyond %u\n", static_cast<unsigned long long>(m_logicFrames), line.screen.c_str(), difference.worst,
                            static_cast<unsigned long long>(difference.over), unsigned(m_options.goldenTolerance.channel));
                if (wanted.size() == pixels.size()) {
                    const std::filesystem::path stem = std::filesystem::path("out") / "golden" / "different" / ("frame-" + std::to_string(m_logicFrames));
                    std::filesystem::create_directories(stem.parent_path());
                    std::vector<uint8_t> opaque = wanted;
                    for (size_t i = 3; i < opaque.size(); i += 4) opaque[i] = 255;
                    writePng(stem.string() + "-want.png", m_renderer->output().width, m_renderer->output().height, opaque);
                    opaque = pixels;
                    for (size_t i = 3; i < opaque.size(); i += 4) opaque[i] = 255;
                    writePng(stem.string() + "-now.png", m_renderer->output().width, m_renderer->output().height, opaque);
                }
                identical = false;
                break;
            }
        }
        if (writer) writer->add(line);
        else if (!checker->check(line)) {
            std::printf("%s\n", checker->report().c_str());
            identical = false;
            break;
        }
        if (!m_chain || m_chain->phase() == BootPhase::Clock) reachedClock = true;
        if (reachedClock) ++clockFrames;
    }
    if (pictureReader) std::printf("golden: pictures off by up to %u, %llu frames not equal, at most %llu pixels beyond %u in a frame\n", widest.worst, static_cast<unsigned long long>(unequal),
                                   static_cast<unsigned long long>(widest.over), unsigned(m_options.goldenTolerance.channel));
    if (checker && identical && checker->compared() != checker->size()) {
        identical = false;
        std::printf("golden: DIFFERENT - file has %llu frames, run compared %llu\n", static_cast<unsigned long long>(checker->size()), static_cast<unsigned long long>(checker->compared()));
    }
    std::string list;
    for (const std::string& name : m_visited) list += (list.empty() ? "" : ", ") + name;
    std::printf("golden: %llu frames %s\nscreens visited: %s\n", static_cast<unsigned long long>(checker ? checker->compared() : m_logicFrames), !identical ? "DIFFERENT" : writer ? "recorded" : "identical", list.c_str());
    if (!identical) m_code = 1;
    if (m_device->validationErrors() != 0) {
        std::printf("golden: %u validation errors\n", m_device->validationErrors());
        m_code = 1;
    }
}

}
