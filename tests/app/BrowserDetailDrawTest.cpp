#include <bit>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Browser/DetailDraw.hpp"
#include "Scene/Browser/DetailInput.hpp"
#include "Scene/Browser/Dialog.hpp"
#include "../Check.hpp"

using namespace scene::browser;

namespace {

std::string fromHex(const std::string& hex) {
    if (hex == "-") return {};
    std::string out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return out;
}

std::vector<int32_t> numbers(const std::string& list) {
    std::vector<int32_t> out;
    if (list == "-") return out;
    std::stringstream in(list);
    std::string item;
    while (std::getline(in, item, ',')) out.push_back(std::stoi(item));
    return out;
}

struct Frame {
    std::string label;
    DetailPage page;
    DetailView view;
    std::map<int32_t, std::string> osd;
    std::map<std::pair<std::string, uint32_t>, int32_t> widths;
    std::vector<DetailString> strings;
};

std::vector<Frame> readFrames(const std::string& path) {
    std::vector<Frame> frames;
    std::ifstream in(path);
    std::string line;
    Frame f;
    while (std::getline(in, line)) {
        std::stringstream s(line);
        std::string key;
        s >> key;
        if (key == "frame") {
            f = {};
            std::string capture, frame;
            int32_t pal, fading, sizeZero;
            s >> capture >> frame >> f.view.count >> pal >> f.view.shade >> fading >> f.view.brightness >> f.view.state >> f.view.selected >> f.view.aspect >> f.view.size >> sizeZero >> f.page.kind >> f.page.length >> f.page.lineBreak;
            f.label = capture + " " + frame;
            f.view.pal = pal != 0;
            f.view.fading = fading != 0;
            f.view.sizeZero = sizeZero != 0;
        } else if (key == "name" || key == "title" || key == "date") {
            std::string hex;
            s >> hex;
            (key == "name" ? f.view.name : key == "title" ? f.page.title : f.page.date) = fromHex(hex);
        } else if (key == "options" || key == "timers") {
            std::string list;
            s >> list;
            (key == "options" ? f.page.options : f.page.timers) = numbers(list);
        } else if (key == "osd") {
            int32_t id;
            std::string hex;
            s >> id >> hex;
            f.osd[id] = fromHex(hex);
        } else if (key == "measure") {
            std::string hex;
            uint32_t ratio;
            int32_t width;
            s >> hex >> ratio >> width;
            f.widths[{fromHex(hex), ratio}] = width;
        } else if (key == "string") {
            std::string hex, colour;
            int32_t placement;
            float x, y;
            uint32_t ratio;
            s >> hex >> placement >> x >> y >> colour >> ratio;
            const std::vector<int32_t> c = numbers(colour);
            f.strings.push_back({fromHex(hex), static_cast<Placement>(placement), static_cast<int32_t>(x), static_cast<int32_t>(y), {c[0], c[1], c[2], c[3]}, std::bit_cast<float>(ratio)});
        } else if (key == "end") {
            frames.push_back(std::move(f));
        }
    }
    return frames;
}

std::string shown(const DetailString& s) {
    char out[64];
    std::snprintf(out, sizeof out, " %d at (%d,%d) colour %d,%d,%d,%d ratio %g", static_cast<int>(s.placement), s.x, s.y, s.colour[0], s.colour[1], s.colour[2], s.colour[3], static_cast<double>(s.ratio));
    return "\"" + s.text + "\"" + out;
}

int captures(const std::string& expected, const std::string& elf) {
    const scene::ProgramImage program = scene::ProgramImage::load(elf);
    const DetailConstants constants = DetailConstants::load(program);
    const std::vector<Frame> frames = readFrames(expected);
    CHECK(!frames.empty());
    int32_t strings = 0;
    for (const Frame& f : frames) {
        bool unmeasured = false;
        const MeasureText measure = [&](const std::string& text, float ratio) {
            const auto found = f.widths.find({text, std::bit_cast<uint32_t>(ratio)});
            if (found == f.widths.end()) {
                unmeasured = true;
                return 0;
            }
            return found->second;
        };
        const OsdString string = [&](int32_t id) {
            const auto found = f.osd.find(id);
            return found == f.osd.end() ? std::string{} : found->second;
        };
        const DetailText got = detailText<scene::EeArithmetic>(f.page, f.view, constants, string, measure);
        if (unmeasured) {
            std::fprintf(stderr, "%s: measures a string the console did not\n", f.label.c_str());
            return 1;
        }
        if (got.strings.size() != f.strings.size()) {
            std::fprintf(stderr, "%s: %zu strings, the console placed %zu\n", f.label.c_str(), got.strings.size(), f.strings.size());
            return 1;
        }
        for (size_t i = 0; i < got.strings.size(); ++i) {
            if (!(got.strings[i] == f.strings[i])) {
                std::fprintf(stderr, "%s: string %zu is %s, the console's %s\n", f.label.c_str(), i, shown(got.strings[i]).c_str(), shown(f.strings[i]).c_str());
                return 1;
            }
        }
        strings += static_cast<int32_t>(got.strings.size());
    }
    std::printf("browser detail draw: %zu frames, %d strings as the console placed them\n", frames.size(), strings);
    return 0;
}

int flow() {
    GuideRamp guide;
    guide.enable(kGuideOptions);
    for (int i = 0; i < 30; ++i) guide.advance();
    CHECK(guide.counter(kGuideOptions) == kGuideFull);
    CHECK(guide.gate(kGuideOptions));

    SaveRecord save;
    save.kind = 17;
    save.flags = 0x24;
    CHECK(detailMode(save) == 0);
    save.kind = 0;
    CHECK(detailMode(save) == 1);
    save.kind = 13;
    save.flags = 0;
    CHECK(!detailMode(save));
    save.kind = 14;
    CHECK(detailMode(save) == 0);

    CHECK(detailHeaderAlpha(0, false) == 127);
    CHECK(detailHeaderAlpha(5, false) == 84);
    CHECK(detailHeaderAlpha(15, false) == 0);
    CHECK(detailHeaderAlpha(20, false) == 0);
    CHECK(detailHeaderAlpha(6, true) == 63);

    DetailPage page;
    page.options = {0, 6, 7, 1, 2};
    page.timers = {9, 9, 9, 9, 9};
    DetailFlow detail;
    std::vector<scene::SoundCommand> sounds;
    detail.open(page, guide);
    CHECK(detail.active());
    CHECK(detail.count() == 1);
    CHECK(!guide.gate(kGuideOptions));
    scene::PadWords down;
    down.repeating = browserpad::Down;
    detail.input(down, false, guide, sounds);
    CHECK(detail.selection() == 0);
    CHECK(sounds.empty());
    for (int i = 0; i < 28; ++i) detail.tail(false, guide);
    CHECK(detail.count() == 29);
    CHECK(!guide.gate(kGuideBack));
    detail.tail(false, guide);
    CHECK(detail.count() == 30);
    CHECK(guide.gate(kGuideBack) && guide.gate(kGuideEnter) && !guide.gate(kGuideOptions));

    detail.input(down, false, guide, sounds);
    CHECK(detail.selection() == 1);
    CHECK(detail.page()->timers == (std::vector<int32_t>{0, 0, 9, 9, 9}));
    CHECK(sounds.size() == 1 && sounds[0].id == kBrowserSound && sounds[0].a2 == 6);
    scene::PadWords up;
    up.repeating = browserpad::Up | browserpad::Down;
    detail.input(up, false, guide, sounds);
    detail.input(up, false, guide, sounds);
    CHECK(detail.selection() == 4);
    detail.input(down, false, guide, sounds);
    CHECK(detail.selection() == 0);

    scene::PadWords last;
    last.repeating = browserpad::Up;
    detail.input(last, false, guide, sounds);
    CHECK(detail.selection() == 4);
    scene::PadWords cross;
    cross.pressed = browserpad::Cross | browserpad::Circle;
    sounds.clear();
    detail.input(cross, false, guide, sounds);
    CHECK(sounds.size() == 1 && sounds[0].a2 == 4 && detail.state() == -1);
    sounds.clear();
    scene::PadWords circle;
    circle.pressed = browserpad::Circle;
    detail.input(circle, false, guide, sounds);
    CHECK(sounds.size() == 1 && sounds[0].a2 == 10);
    CHECK(!guide.gate(kGuideBack));
    for (int i = 0; i < 30; ++i) detail.tail(false, guide);
    CHECK(detail.count() == 0);
    CHECK(detail.active());
    detail.input({}, false, guide, sounds);
    CHECK(!detail.active());
    CHECK(!detail.page());

    detail.open(page, guide);
    for (int i = 0; i < 24; ++i) detail.tail(true, guide);
    CHECK(detail.count() == 25);
    CHECK(guide.gate(kGuideEnter));
    return 0;
}

int unit() {
    CHECK(detailCounterStep(29, 1, false) == 30);
    CHECK(detailCounterStep(30, 1, false) == 30);
    CHECK(detailCounterStep(25, 1, true) == 25);
    CHECK(detailCounterStep(1, -1, false) == 0);
    CHECK(detailCounterStep(0, -1, false) == 0);
    CHECK(detailBlend(30, 64, false) == 64);
    CHECK(detailBlend(15, 115, false) == 57);
    CHECK(detailBlend(13, 115, true) == 59);
    CHECK(detailShadeStep(0, 1, 4) == 1);
    CHECK(detailShadeStep(15, 1, 4) == 15);
    CHECK(detailShadeStep(15, -1, 0) == 14);
    CHECK(detailShadeStep(0, -1, 0) == 0);
    CHECK(detailTextAlpha<scene::EeArithmetic>(15, false, false, 0) == 0);
    CHECK(detailTextAlpha<scene::EeArithmetic>(16, false, false, 0) == 8);
    CHECK(detailTextAlpha<scene::EeArithmetic>(30, false, false, 0) == 127);
    CHECK(detailTextAlpha<scene::EeArithmetic>(12, true, false, 0) == 0);
    CHECK(detailTextAlpha<scene::EeArithmetic>(25, true, false, 0) == 128);
    CHECK(detailTextAlpha<scene::EeArithmetic>(30, false, true, 64) == 63);
    DetailPage page;
    page.timers = {0, 29, 30};
    advanceTimers(page, false);
    CHECK(page.timers == (std::vector<int32_t>{1, 30, 30}));
    page.timers = {24, 25};
    advanceTimers(page, true);
    CHECK(page.timers == (std::vector<int32_t>{25, 25}));
    const OsdString string = [](int32_t id) {
        switch (id) {
        case 60: return std::string("Counting...");
        case 61: return std::string("Size ? KB");
        case 64: return std::string("%d KB");
        case 65: return std::string("%d,%03d KB");
        case 453: return std::string("%d MB");
        case 454: return std::string("%d,%03d MB");
        default: return std::string();
        }
    };
    CHECK(detailSizeText(-1, string) == "Counting...");
    CHECK(detailSizeText(-5, string) == "Size ? KB");
    CHECK(detailSizeText(999, string) == "999 KB");
    CHECK(detailSizeText(1000, string) == "1,000 KB");
    CHECK(detailSizeText(10000, string) == "10 MB");
    CHECK(detailSizeText(1022977, string) == "1,000 MB");
    const MeasureText eight = [](const std::string& text, float) { return static_cast<int32_t>(text.size()) * 8; };
    CHECK(detailName("Memory Card", eight, 1.0f) == "Memory Card");
    CHECK(detailName(std::string(60, 'W'), eight, 1.0f) == std::string(32, 'W') + "\xe2\x80\xa6");
    return flow();
}

}

int main(int argc, char** argv) {
    if (argc >= 4 && std::string(argv[1]) == "captures") return captures(argv[2], argv[3]);
    return unit();
}
