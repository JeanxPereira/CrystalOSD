#include "Scene/Browser/DetailDraw.hpp"

#include <algorithm>
#include <utility>

namespace scene::browser {

namespace {

constexpr uint32_t kColourTable = 0x348b20;
constexpr uint32_t kHeaderRatio = 0x36fcd4;
constexpr uint32_t kDateRatio = 0x36fcd8;
constexpr uint32_t kSizeRatio = 0x36fcdc;
constexpr uint32_t kTitleRatios = 0x2bd140;
constexpr uint32_t kCentreScale = 0x36fdac;
constexpr uint32_t kRightScale = 0x36fda4;
constexpr uint32_t kLineScale = 0x36fdb8;
constexpr uint32_t kHintStep = 0x36fcec;
constexpr uint32_t kHintStepPal = 0x36fce8;
constexpr uint32_t kAngleWrap = 0x36fdc0;
constexpr int32_t kHintRow = 179, kHintRowWide = 168;
constexpr int32_t kHeaderRow = 103;
constexpr int32_t kQuestionRow = 128, kAnswerRow = 148;
constexpr float kTargetRatio = 0.65f;

constexpr const char* kEllipsis = "\xe2\x80\xa6";
constexpr int32_t kNameWidth = 360;
constexpr int32_t kNameCharacters = 33;
constexpr int32_t kTitleBytes = 48;
constexpr int32_t kNameY = 42;
constexpr int32_t kTitleY = 56;
constexpr int32_t kTitleFirstY = 55;
constexpr int32_t kTitleSecondY = 71;
constexpr int32_t kDateY = 78;
constexpr int32_t kDateTwoLinesY = 87;
constexpr int32_t kSizeBelow = 10;
constexpr int32_t kOptionsTop = 121;
constexpr int32_t kOptionX = -4;
constexpr int32_t kShadeMax = 15;
constexpr int32_t kTextCap = 128;

constexpr std::array<std::pair<int32_t, int32_t>, 8> kOptionStrings{{{0, 23}, {1, 24}, {2, 411}, {3, 391}, {4, 419}, {6, 371}, {7, 382}, {8, 356}}};

int32_t optionString(int32_t option) {
    for (const auto& [id, string] : kOptionStrings)
        if (id == option) return string;
    return 1;
}

std::string format(const std::string& pattern, std::initializer_list<int32_t> args) {
    std::string out;
    auto next = args.begin();
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != '%') {
            out += pattern[i];
            continue;
        }
        size_t j = i + 1;
        const bool zero = j < pattern.size() && pattern[j] == '0';
        if (zero) ++j;
        int32_t width = 0;
        while (j < pattern.size() && pattern[j] >= '0' && pattern[j] <= '9') width = width * 10 + (pattern[j++] - '0');
        if (j >= pattern.size() || pattern[j] != 'd' || next == args.end()) {
            out += pattern[i];
            continue;
        }
        std::string digits = std::to_string(*next++);
        if (static_cast<int32_t>(digits.size()) < width) digits.insert(0, static_cast<size_t>(width) - digits.size(), zero ? '0' : ' ');
        out += digits;
        i = j;
    }
    return out;
}

size_t characterEnd(const std::string& text, size_t at) {
    const auto lead = static_cast<uint8_t>(text[at]);
    const size_t length = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
    return std::min(text.size(), at + length);
}

int32_t half(int32_t n) { return n / 2; }

}

DetailConstants DetailConstants::load(const ProgramImage& program) {
    DetailConstants c;
    for (uint32_t i = 0; i < 2; ++i)
        for (uint32_t k = 0; k < 3; ++k) c.colours[i][k] = program.integer(kColourTable + 12u * i + 4u * k);
    c.headerRatio = program.single(kHeaderRatio);
    c.dateRatio = program.single(kDateRatio);
    c.sizeRatio = program.single(kSizeRatio);
    for (uint32_t i = 0; i < 8; ++i) c.titleRatios[i] = program.single(kTitleRatios + 4u * i);
    c.centreScale = program.single(kCentreScale);
    c.lineScale = program.single(kLineScale);
    c.rightScale = program.single(kRightScale);
    c.hintStep = program.single(kHintStep);
    c.hintStepPal = program.single(kHintStepPal);
    for (uint32_t i = 0; i < 7; ++i) c.wrap[i] = program.single(kAngleWrap + 4u * i);
    return c;
}

int32_t detailFull(bool pal) { return pal ? 25 : 30; }

// HDD OSD 0x253488: the page counter 0x370730 + the step 0x370738, clamped to 0..full (0x24DFA8).
int32_t detailCounterStep(int32_t count, int32_t step, bool pal) { return std::clamp(count + step, 0, detailFull(pal)); }

// HDD OSD 0x242FA8: the fixed alpha of the background blend, count * transparency / full.
int32_t detailBlend(int32_t count, int32_t transparency, bool pal) { return count * transparency / detailFull(pal); }

// HDD OSD 0x241618: 255 * (count - 15) / 30 from count 16 (PAL: - 12, / 25, from 13), times 0x2644E8's factor, capped at 128.
template <class A>
int32_t detailTextAlpha(int32_t count, bool pal, bool fading, int32_t brightness) {
    const int32_t start = pal ? 12 : 15;
    const int32_t v = count <= start ? 0 : 255 * (count - start) / detailFull(pal);
    const float factor = fading ? A::mul(static_cast<float>(128 - brightness), 0.0078125f) : 1.0f;
    const int32_t scaled = A::toInt(A::mul(static_cast<float>(v), factor));
    return scaled > kTextCap ? kTextCap : scaled;
}

// HDD OSD 0x243038 (mode 0): +1 up to 15 while the option state is 1 with sub-state 4, else -1 down to 0.
int32_t detailShadeStep(int32_t shade, int32_t state, int32_t sub) {
    return state == 1 && sub == 4 ? std::min(shade + 1, kShadeMax) : std::max(shade - 1, 0);
}

// HDD OSD 0x2403E8: the size in KB as the page shows it.
std::string detailSizeText(int32_t kb, const OsdString& string) {
    if (kb == -1) return string(60);
    if (kb < 0) return string(61);
    if (kb < 10000) return kb < 1000 ? format(string(64), {kb}) : format(string(65), {kb / 1000, kb % 1000});
    const int32_t mb = (kb + 1023) >> 10;
    return mb < 1000 ? format(string(453), {mb}) : format(string(454), {mb / 1000, mb % 1000});
}

// HDD OSD 0x2433C8(out, name, 360, 33): room = 360 - width("…"); a prefix within room keeps its end and skips
// (room - width) >> 5 characters unmeasured; wider than 360 or 33 characters back to the kept end, then "…".
std::string detailName(const std::string& name, const MeasureText& measure, float ratio) {
    const int32_t room = kNameWidth - measure(kEllipsis, ratio);
    if (room < 0) return kEllipsis;
    std::string out;
    size_t kept = 0;
    int32_t skip = 0;
    int32_t left = kNameCharacters - 1;
    for (size_t at = 0; at < name.size() && name[at] != '\0';) {
        const size_t end = characterEnd(name, at);
        out.append(name, at, end - at);
        at = end;
        if (left == 0) return out.substr(0, kept) + kEllipsis;
        if (skip != 0) {
            --skip;
            kept = out.size();
        } else {
            const int32_t width = measure(out, ratio);
            if (room < width) {
                if (kNameWidth < width) return out.substr(0, kept) + kEllipsis;
            } else {
                skip = (room - width) >> 5;
                kept = out.size();
            }
        }
        --left;
    }
    return out;
}

// HDD OSD 0x24DFC8: the angle brought into -pi..pi by whole turns.
template <class A>
float detailAngle(float a, const std::array<float, 7>& w) {
    const bool inside = a <= 0.0f ? w[1] >= -a : w[0] >= a;
    if (!inside) a = A::sub(a, A::mul(static_cast<float>(A::toInt(A::div(a, w[2]))), w[2]));
    if (w[3] < a) return A::sub(a, w[4]);
    if (a < w[5]) return A::add(a, w[6]);
    return a;
}

template <class A>
DetailText detailText(const DetailPage& page, const DetailView& view, const DetailConstants& c, const OsdString& string, const MeasureText& measure) {
    DetailText out;
    const int32_t alpha = std::max(detailTextAlpha<A>(view.count, view.pal, view.fading, view.brightness) - 6 * view.shade, 0);
    out.alpha = alpha;
    const std::array<int32_t, 4> grey{c.colours[0][0], c.colours[0][1], c.colours[0][2], alpha};
    const std::array<int32_t, 4> yellow{c.colours[1][0], c.colours[1][1], c.colours[1][2], alpha};

    auto place = [&](Placement placement, int32_t dx, int32_t y, const std::string& text, const std::array<int32_t, 4>& colour, float ratio) {
        if (view.pal) {
            const float scale = placement == Placement::Centre ? c.centreScale : placement == Placement::Line ? c.lineScale : c.rightScale;
            y = A::toInt(A::mul(static_cast<float>(y), scale));
        }
        const int32_t width = measure(text, ratio);
        const int32_t x = placement == Placement::Right ? kDetailAreaX + kDetailAreaWidth - width
                                                        : kDetailAreaX + half(kDetailAreaWidth) - half(width) + dx;
        out.strings.push_back({text, placement, x, y, colour, ratio});
    };

    place(Placement::Centre, 0, kNameY, detailName(view.name, measure, c.headerRatio), grey, c.headerRatio);

    const std::string title = page.title.substr(0, std::min<size_t>(page.title.size(), kTitleBytes));
    const bool two = page.lineBreak != 0 && page.lineBreak < page.length;
    const auto split = static_cast<size_t>(std::max(page.lineBreak, 0));
    const std::string first = two ? title.substr(0, std::min(split, title.size())) : title;
    const std::string second = two && split < page.title.size() ? page.title.substr(split, kTitleBytes) : std::string{};
    int32_t size = static_cast<int32_t>(c.titleRatios.size()) - 1;
    for (int32_t i = two ? 1 : 0; i < static_cast<int32_t>(c.titleRatios.size()); ++i) {
        const float ratio = c.titleRatios[static_cast<size_t>(i)];
        if (measure(first, ratio) >= kDetailAreaWidth) continue;
        if (measure(second, ratio) < kDetailAreaWidth) {
            size = i;
            break;
        }
    }
    out.titleSize = size;
    const float titleRatio = c.titleRatios[static_cast<size_t>(size)];
    const Placement titlePlacement = page.kind == 17 || page.kind == 18 ? Placement::Line : Placement::Centre;
    place(titlePlacement, 0, two ? kTitleFirstY : kTitleY, first, yellow, titleRatio);
    place(titlePlacement, 0, kTitleSecondY, second, yellow, titleRatio);

    const int32_t y = two ? kDateTwoLinesY : kDateY;
    place(measure(page.date, c.dateRatio) < kDetailAreaWidth ? Placement::Centre : Placement::Right, 0, y, page.date, grey, c.dateRatio);
    place(Placement::Centre, 0, y + kSizeBelow, detailSizeText(view.sizeZero ? 0 : view.size, string), grey, c.sizeRatio);

    const bool menu = view.state != -1 && view.state != 2;
    if (menu && view.sub != 0 && (view.state == 0 || view.state == 6 || view.state == 1)) {
        const std::string name = string(view.state == 1 ? 24 : view.state == 6 ? 371 : 23);
        if (view.state == 1 || view.sub < 6) {
            place(Placement::Centre, kOptionX, kHeaderRow, name, yellow, 1.0f);
        } else {
            const std::string text = name + " \ar0.65\ao004 " + view.target + "\ar0.00";
            const bool fits = measure("\ao004 " + view.target, kTargetRatio) + measure(name, 1.0f) < kDetailAreaWidth;
            place(fits ? Placement::Centre : Placement::Right, 0, kHeaderRow, text, yellow, 1.0f);
        }
        const bool ask = view.state == 1 ? view.sub == 3 : view.sub >= 10;
        if (ask) {
            const int32_t shown = view.state == 1 || view.sub <= 12 ? alpha : alpha >> 2;
            const std::array<int32_t, 4> faint{grey[0], grey[1], grey[2], shown};
            place(Placement::Centre, 0, kQuestionRow, string(48), faint, 1.0f);
            const std::string row = "\ac" + std::to_string(view.answer == 1 ? 2 : 4) + string(49) + "    \ac" + std::to_string(view.answer == 1 ? 4 : 2) + string(50);
            place(Placement::Centre, 0, kAnswerRow, row, faint, 1.0f);
        }
    }

    if ((view.state == -1 || view.state == 2) && alpha != 0) {
        out.options = true;
        const auto n = static_cast<int32_t>(page.options.size());
        int32_t top = kOptionsTop, step = 22;
        if (n >= 4) {
            top -= two ? 10 : 15;
            step -= 8;
        } else if (n == 3) {
            top -= 10;
            step -= 3;
        }
        const int32_t lift = view.aspect == 2 ? -3 : 0;
        for (int32_t i = 0; i < n; ++i) {
            const int32_t timer = i < static_cast<int32_t>(page.timers.size()) ? page.timers[static_cast<size_t>(i)] : detailFull(view.pal);
            const int32_t d = (detailFull(view.pal) - timer) * 2;
            const std::array<int32_t, 4> colour = view.selected == i ? std::array<int32_t, 4>{d + 30, d + 110, d + 156, alpha} : std::array<int32_t, 4>{44, 44, 44, alpha};
            place(Placement::Centre, kOptionX, top + step * i + lift, string(optionString(page.options[static_cast<size_t>(i)])), colour, 1.0f);
        }
    }
    if (view.hint != -1) {
        const float phase = A::add(view.hintPhase, view.pal ? c.hintStepPal : c.hintStep);
        out.hintPhase = phase;
        const float s = A::sinf(detailAngle<A>(phase, c.wrap));
        const float v = s <= 0.0f ? A::mul(-s, 127.0f) : A::mul(s, 127.0f);
        const bool wide = view.aspect == 2;
        const std::string text = string(view.hint);
        int32_t i = wide ? 3 : 1;
        for (; i < static_cast<int32_t>(c.titleRatios.size()) - 1; ++i)
            if (measure(text, c.titleRatios[static_cast<size_t>(i)]) < kDetailAreaWidth) break;
        place(Placement::Centre, 0, wide ? kHintRowWide : kHintRow, text, {grey[0], grey[1], grey[2], A::toInt(v)}, c.titleRatios[static_cast<size_t>(i)]);
    }
    return out;
}

// HDD OSD 0x23FEA0: each row's timer rises by one per draw of the options, up to the full count.
void advanceTimers(DetailPage& page, bool pal) {
    for (int32_t& timer : page.timers) timer = std::min(timer + 1, detailFull(pal));
}

#ifndef SCENE_NATIVE_ONLY
template int32_t detailTextAlpha<EeArithmetic>(int32_t, bool, bool, int32_t);
template DetailText detailText<EeArithmetic>(const DetailPage&, const DetailView&, const DetailConstants&, const OsdString&, const MeasureText&);
#endif
template int32_t detailTextAlpha<NativeArithmetic>(int32_t, bool, bool, int32_t);
template DetailText detailText<NativeArithmetic>(const DetailPage&, const DetailView&, const DetailConstants&, const OsdString&, const MeasureText&);

}
