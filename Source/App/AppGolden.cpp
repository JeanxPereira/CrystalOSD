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
#include "App/Host/OutputShape.hpp"
#include "App/NativeFrames.hpp"

namespace app {

void App::runGolden() {
    const bool wide = m_options.goldenShape == "16:9";
    m_frameWidth = wide ? kWideFrameWidth : scene::kLayoutWidth;
    const bool doubled = m_options.goldenOutput == "x2-msaa4";
    m_renderer->configure(render::NativeOutput{uint32_t(m_frameWidth) * (doubled ? 2u : 1u), doubled ? 896u : 448u, doubled ? 4u : 1u, m_panel.graphics.deepColour});
    m_renderer->setSmoothTextures(m_panel.graphics.smoothTextures);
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
    struct Stretch {
        uint64_t first, last;
        std::string screen;
        uint64_t over;
        uint32_t worst;
        uint64_t worstFrame;
        std::vector<uint8_t> sheet;
    };
    std::vector<Stretch> stretches;
    const std::filesystem::path differentFolder = std::filesystem::path("out") / "golden" / "different";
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
            const uint32_t referenceWidth = pictureReader->width();
            const uint32_t columns = referenceWidth - 3 * (referenceWidth / uint32_t(scene::kLayoutWidth));
            const uint32_t outputWidth = m_renderer->output().width;
            const bool read = pictureReader->next(wanted);
            const bool cropped = referenceWidth != outputWidth;
            const uint32_t referenceHeight = m_renderer->output().height;
            const uint32_t bar = referenceHeight / 8;
            const PictureDifference difference = !read ? PictureDifference{255, pixels.size() / 4}
                : cropped ? comparePicturesCropped(wanted, referenceWidth, pixels, outputWidth, (outputWidth - referenceWidth) / 2, columns, bar, referenceHeight - 2 * bar, m_options.goldenTolerance.channel)
                          : comparePictures(wanted, pixels, m_options.goldenTolerance.channel);
            if (cropped) {
                if (!m_options.goldenTolerance.accepts(difference)) {
                    if (stretches.empty() || stretches.back().last + 1 != m_logicFrames || stretches.back().screen != line.screen) stretches.push_back({m_logicFrames, m_logicFrames, line.screen, 0, 0, m_logicFrames, {}});
                    if (difference.over > stretches.back().over || stretches.back().sheet.empty()) {
                        {
                            const uint32_t height = m_renderer->output().height;
                            const uint32_t left = (outputWidth - referenceWidth) / 2;
                            std::vector<uint8_t> sheet(size_t(columns) * height * 3 * 4, 255);
                            for (uint32_t y = 0; y < height; ++y)
                                for (uint32_t x = 0; x < columns; ++x) {
                                    const uint8_t* a = &wanted[(size_t(y) * referenceWidth + x) * 4];
                                    const uint8_t* b = &pixels[(size_t(y) * outputWidth + left + x) * 4];
                                    for (size_t c = 0; c < 3; ++c) {
                                        sheet[(size_t(y) * columns + x) * 4 + c] = a[c];
                                        sheet[(size_t(y + height) * columns + x) * 4 + c] = b[c];
                                        sheet[(size_t(y + 2 * height) * columns + x) * 4 + c] = uint8_t(std::min(255, std::abs(int(a[c]) - int(b[c])) * 8));
                                    }
                                }
                            stretches.back().sheet = std::move(sheet);
                            stretches.back().worstFrame = m_logicFrames;
                        }
                    }
                    stretches.back().last = m_logicFrames;
                    stretches.back().over = std::max(stretches.back().over, difference.over);
                    stretches.back().worst = std::max(stretches.back().worst, difference.worst);
                    ++unequal;
                    widest.worst = std::max(widest.worst, difference.worst);
                    widest.over = std::max(widest.over, difference.over);
                    identical = false;
                }
                if (writer) writer->add(line);
                else if (!checker->check(line)) {
                    std::printf("%s\n", checker->report().c_str());
                    identical = false;
                    break;
                }
                if (!m_chain || m_chain->phase() == BootPhase::Clock) reachedClock = true;
                if (reachedClock) ++clockFrames;
                continue;
            }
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
    for (const Stretch& stretch : stretches) {
        if (!stretch.sheet.empty()) {
            const uint32_t columns = uint32_t(stretch.sheet.size() / 4 / (m_renderer->output().height * 3));
            std::filesystem::create_directories(differentFolder);
            writePng(differentFolder / ("crop-" + std::to_string(stretch.first) + "-" + std::to_string(stretch.worstFrame) + ".png"), columns, m_renderer->output().height * 3, stretch.sheet);
        }
        std::printf("crop differs: frames %llu-%llu (%s), up to %llu pixels, worst channel %u\n", static_cast<unsigned long long>(stretch.first), static_cast<unsigned long long>(stretch.last), stretch.screen.c_str(), static_cast<unsigned long long>(stretch.over), stretch.worst);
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
