#include "Scene/Browser/Chrome.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include "Scene/Browser/Dialog.hpp"
#include "Scene/DrawList.hpp"

namespace scene::browser {

namespace {

constexpr int32_t kGuideSheet = 3;
constexpr int32_t kBackgroundSheet = 7;
constexpr int32_t kGuideTop = 0xc9 - 2;
constexpr float kTitleRatio = 0.77f;
constexpr float kRightTitleRatio = 0.8f;
constexpr int32_t kSaveTitleRows[2] = {31, 45};
constexpr float kDialogRatio = 1.0f;
constexpr float kGuideRatio = 0.8f;
constexpr int32_t kTitleY = 31;
constexpr int32_t kGuideLabelY = 0xc9;
constexpr uint32_t kDetailGradientZ = 0xffff6;
constexpr uint32_t kDetailShadeZ = 0xffff7;

struct Blend {
    BlendOp op = BlendOp::Opaque;
    uint8_t constant = 0;
};

Blend blendOf(const ChromeData& data, int32_t mode, int32_t fix = -1) {
    const BlendRow& row = data.blendRows[static_cast<size_t>(mode)];
    const int32_t a = row.a, b = row.b, c = row.c, d = row.d;
    const int32_t table = row.table;
    const uint8_t constant = static_cast<uint8_t>(fix >= 0 ? fix : table);
    if (a == 0 && b == 1 && c == 0 && d == 1) return {BlendOp::AlphaOver, 0};
    if (a == 0 && b == 1 && c == 2 && d == 1) return {BlendOp::FixedOver, constant};
    if (a == 0 && b == 2 && c == 2 && d == 1) return {BlendOp::FixedAdd, constant};
    if (a == 2 && b == 0 && c == 2 && d == 1) return {BlendOp::SubtractFixed, constant};
    if (a == 2 && b == 0 && c == 0 && d == 1) return {BlendOp::Subtract, 0};
    throw std::runtime_error("browser chrome: blend mode " + std::to_string(mode) + " is not one the page uses");
}

Vertex corner(float x, float y, uint32_t z, float u, float v, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return {x, y, z, u, v, 1, r, g, b, a};
}

Material textured(int32_t sheet, bool bilinear, Blend blend) {
    Material m;
    m.source = SourceKind::Texture;
    m.texture = sheet;
    m.sampling = Sampling::Clamp;
    m.bilinear = bilinear;
    m.blend = blend.op;
    m.blendConstant = blend.constant;
    return m;
}

Material flat(Blend blend) {
    Material m;
    m.blend = blend.op;
    m.blendConstant = blend.constant;
    return m;
}

using CornerColours = std::array<std::array<uint8_t, 3>, 4>;

// The 640-wide gradient as the console draws it, centred; a wider frame gets a quad on each side, the corner colours carried on
// along their rows and clamped.
void gradientQuad(DrawList& out, DrawState state, const CornerColours& colours, int32_t width, float height, uint32_t z) {
    const float layout = static_cast<float>(kLayoutWidth);
    state.anchor = Anchor::Centre;
    out.state(state);
    const std::array<std::array<float, 2>, 4> where{{{0, 0}, {layout, 0}, {0, height}, {layout, height}}};
    std::vector<Vertex> strip;
    for (size_t i = 0; i < 4; ++i) strip.push_back(corner(where[i][0], where[i][1], z, 0, 0, colours[i][0], colours[i][1], colours[i][2], 0x80));
    out.strip(strip);
    const int32_t left = layoutLeft(width);
    if (left == 0) return;
    const auto carried = [&](size_t near, size_t far, size_t k, float sign) {
        const float step = (static_cast<float>(colours[far][k]) - static_cast<float>(colours[near][k])) * static_cast<float>(left) / layout;
        return static_cast<uint8_t>(std::clamp(std::lround(static_cast<float>(colours[near][k]) - sign * step), 0L, 255L));
    };
    state.anchor = Anchor::Frame;
    out.state(state);
    const float l = static_cast<float>(left), r = static_cast<float>(left + kLayoutWidth), edge = static_cast<float>(width);
    strip.clear();
    for (size_t i = 0; i < 4; ++i) {
        const size_t row = i & 2, near = row, far = row + 1;
        const bool leftHand = (i & 1) == 0;
        const float x = leftHand ? 0.0f : l;
        const auto channel = [&](size_t k) { return leftHand ? carried(near, far, k, 1.0f) : colours[near][k]; };
        strip.push_back(corner(x, where[i][1], z, 0, 0, channel(0), channel(1), channel(2), 0x80));
    }
    out.strip(strip);
    strip.clear();
    for (size_t i = 0; i < 4; ++i) {
        const size_t row = i & 2, near = row + 1, far = row;
        const bool rightHand = (i & 1) != 0;
        const float x = rightHand ? edge : r;
        const auto channel = [&](size_t k) { return rightHand ? carried(near, far, k, 1.0f) : colours[near][k]; };
        strip.push_back(corner(x, where[i][1], z, 0, 0, channel(0), channel(1), channel(2), 0x80));
    }
    out.strip(strip);
}

}

Chrome::Chrome(std::shared_ptr<const ChromeData> data, Text& text) : m_data(std::move(data)), m_text(text) {}

int32_t Chrome::titleAlpha(int32_t c) {
    return c < 0xb ? 0 : ((c - 0xa) * 0x80 - (c - 0xa)) / (0x1a - 0xa);
}

int32_t Chrome::guideAlpha(int32_t counter) {
    return std::min(counter * 8, 0x80);
}

void Chrome::background(Frame& frame, const ChromeState& s) {
    frame.width = s.width;
    frame.height = s.height;
    frame.left = layoutLeft(s.width);
    frame.textureSet = TextureSet::Browser;
    m_text.beginFrame(kLayoutWidth, s.height);
    DrawList out(frame, true);
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);

    out.state({"browser clear", TargetName::Display, PassTopology::Sprites, flat({BlendOp::Opaque, 0}), false});
    out.sprite(corner(-2, 0, 0, 0, 0, 0, 0, 0, 0x80), corner(w - 2, h, 0, 0, 0, 0, 0, 0, 0x80));

    Material gradient = flat({BlendOp::Opaque, 0});
    gradient.gouraud = true;
    const CornerColours colours{{{0xac, 0xac, 0xac}, {0x52, 0x52, 0x48}, {0x7a, 0x7a, 0x7a}, {0x2a, 0x2a, 0x20}}};
    gradientQuad(out, {"browser gradient", TargetName::Display, PassTopology::Triangles, gradient, false}, colours, s.width, h, 4);

    const int32_t c = s.fadeCounter;
    if (c == 0) return;
    const int32_t layers = ((c < 0 ? c + 3 : c) >> 2) + 4;
    const int32_t spare = (frame.left + 63) / 64;
    for (int32_t k = 0; k < 8; ++k) {
        const Blend blend = blendOf(*m_data, k < layers ? 6 : 7, 0x80);
        out.state({"browser tiles", TargetName::Display, PassTopology::Sprites, textured(kBackgroundSheet, false, blend), false, std::nullopt, Anchor::Centre});
        const float offset = static_cast<float>(m_data->tileOffsets[static_cast<size_t>(k)] + 8) / 16.0f;
        for (int32_t row = 0; row < 4; ++row)
            for (int32_t col = -spare; col < 10 + spare; ++col) {
                const float x = static_cast<float>(col * 64) + offset, y = static_cast<float>(row * 64) + offset;
                out.sprite(corner(x, y, 5, 0, 0, 0x80, 0x80, 0x80, 0x80), corner(x + 64, y + 64, 5, 63, 63, 0x80, 0x80, 0x80, 0x80));
            }
    }
}

// HDD OSD 0x257370 and 0x24D4C0..0x24D4F0: the first ratio of 0x2BD140[2..7] under which both lines measure less than
// the area (width / 2 + 8 to width - 24), each line right-aligned at y 31 and 45, scaled by 0x36FDA4 (0x36FDB4 for
// kinds 0x11 and 0x12) on PAL.
void Chrome::saveTitle(const RightSaveTitle& title, const ChromeState& s, TextFrame& text) {
    const int32_t areaX = kLayoutWidth / 2 + 8;
    const int32_t areaW = kLayoutWidth - 24 - areaX;
    float ratio = 1.0f;
    for (uint32_t i = 2; i < 8; ++i) {
        ratio = m_data->saveTitleRatios[i];
        if (m_text.widthAt(title.first, ratio) < areaW && m_text.widthAt(title.second, ratio) < areaW) break;
    }
    const float scale = title.line ? m_data->saveLineScale : m_data->saveTitleScale;
    const std::array<const std::string*, 2> lines{&title.first, &title.second};
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i]->empty()) continue;
        const int32_t y = s.pal ? toInt(static_cast<float>(kSaveTitleRows[i]) * scale) : kSaveTitleRows[i];
        const int32_t wide = m_text.widthAt(*lines[i], ratio);
        m_text.putAt(*lines[i], areaX + areaW - wide, y, 0x6e, 0x6e, 0, title.alpha, ratio, text, Anchor::Right);
    }
}

void Chrome::overlay(Frame& frame, const ChromeState& s) {
    DrawList out(frame, true);
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
    out.cut();

    {
        TextFrame text;
        m_text.putAt(s.leftTitle, 24, kTitleY, 0x60, 0x60, 0x60, titleAlpha(s.pageFade), kTitleRatio, text, Anchor::Left);
        if (!s.rightTitle.empty()) {
            const int32_t width = m_text.widthAt(s.rightTitle, kRightTitleRatio);
            m_text.putAt(s.rightTitle, kLayoutWidth - 24 - width, kTitleY, 0x6e, 0x6e, 0, 0x80, kRightTitleRatio, text, Anchor::Right);
        }
        if (s.saveTitle) saveTitle(*s.saveTitle, s, text);
        emitText(out, text, "browser text");
        out.cut();
    }

    if (s.dialogCount > 0 && s.dialogKind == 0) {
        const int32_t length = dialogLength(s.pal);
        const int32_t n = std::min(s.dialogCount, length);
        const Blend panel = blendOf(*m_data, 3, n * 0x54 / length);
        out.state({"browser dialog panel", TargetName::Display, PassTopology::Sprites, flat(panel), false});
        out.sprite(corner(0, 0, 4, 0, 0, 0, 0, 0, 0x80), corner(w, h, 4, 0, 0, 0, 0, 0, 0x80));
        out.cut();
        std::vector<std::string> lines;
        for (const int32_t id : {0x15c, 0x15d, 0x15e, 0x15f}) {
            std::string line = m_text.osdString(id);
            if (line.empty()) break;
            lines.push_back(std::move(line));
        }
        TextFrame text;
        const int32_t alpha = (n << 7) / length;
        for (size_t i = 0; i < lines.size(); ++i) {
            const int32_t width = m_text.widthAt(lines[i], kDialogRatio);
            const int32_t y = 16 * static_cast<int32_t>(i) + 0x68 - 8 * (static_cast<int32_t>(lines.size()) - 1);
            m_text.putAt(lines[i], kLayoutWidth / 2 - width / 2, y, 0x60, 0x60, 0x60, alpha, kDialogRatio, text);
        }
        emitText(out, text, "browser text");
        out.cut();
    }

    {
        const float band = s.pal ? 0x20 : 0x1c;
        out.state({"browser bands", TargetName::Display, PassTopology::Sprites, flat({BlendOp::Opaque, 0}), false});
        out.sprite(corner(0, 0, 0xffffe, 0, 0, 0, 0, 0, 0x80), corner(w, band, 0xffffe, 0, 0, 0, 0, 0, 0x80));
        out.sprite(corner(0, h - band, 0xffffe, 0, 0, 0, 0, 0, 0x80), corner(w, h, 0xffffe, 0, 0, 0, 0, 0, 0x80));
        out.cut();
    }

    {
        const int32_t row = m_text.osdLanguage();
        for (const GuideSlot& slot : s.guide) {
            if (slot.counter == 0) continue;
            const int32_t picture = s.videoSwap && slot.slot == 1 ? 2 : s.videoSwap && slot.slot == 2 ? 1 : slot.slot;
            const int32_t alpha = guideAlpha(slot.counter);
            int32_t x;
            if (slot.slot == 3) x = kLayoutWidth - m_text.widthAt(slot.label, kGuideRatio) - 0x34;
            else x = m_data->guideX.at(static_cast<size_t>(row))[static_cast<size_t>(picture)];
            const Anchor anchor = slot.slot == 3 ? Anchor::Right : edgeAnchor(x);
            TextFrame text;
            m_text.putAt(slot.label, x + 0x1c, kGuideLabelY, 0x60, 0x60, 0x60, alpha, kGuideRatio, text, anchor);
            emitText(out, text, "browser text");
            out.state({"browser guide picture", TargetName::Display, PassTopology::Sprites, textured(kGuideSheet, true, blendOf(*m_data, 1)), false, std::nullopt, anchor});
            const float u = picture >= 2 ? 32.5f : 0.5f, v = picture == 1 || picture == 2 ? 32.5f : 0.5f;
            const float fx = static_cast<float>(x), fy = static_cast<float>(kGuideTop) + 0.5f;
            const uint8_t a = static_cast<uint8_t>(alpha);
            out.sprite(corner(fx, fy, 8, u, v, 0x80, 0x80, 0x80, a), corner(fx + 24, fy + 12, 8, u + 31, v + 31, 0x80, 0x80, 0x80, a));
            out.cut();
        }
    }

    if (s.fadeAlpha >= 0) {
        out.state({"browser fade", TargetName::Display, PassTopology::Sprites, flat(blendOf(*m_data, 1)), false});
        const uint8_t a = static_cast<uint8_t>(s.fadeAlpha);
        out.sprite(corner(0, 0, 0xfffff, 0, 0, 0, 0, 0, a), corner(w, h, 0xffffd, 0, 0, 0, 0, 0, a));
    }
    m_text.assignGlyphs(frame);
}

DetailText Chrome::detail(Frame& frame, const ChromeState& s, const DetailPage& page, const DetailView& view, const DetailConstants& constants) {
    DrawList out(frame, true);
    out.cut();
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
    if (page.kind != 0) {
        Material gradient = flat(blendOf(*m_data, 3, detailBlend(view.count, page.transparency, view.pal)));
        gradient.gouraud = true;
        CornerColours colours;
        for (size_t i = 0; i < 4; ++i)
            for (size_t k = 0; k < 3; ++k) colours[i][k] = static_cast<uint8_t>(page.colours[4 * i + k]);
        gradientQuad(out, {"browser detail gradient", TargetName::Display, PassTopology::Triangles, gradient, false}, colours, s.width, h, kDetailGradientZ);
        out.cut();
    }
    if (view.shade != 0) {
        out.state({"browser detail shade", TargetName::Display, PassTopology::Sprites, flat(blendOf(*m_data, 2)), false});
        const auto grey = static_cast<uint8_t>(4 * view.shade);
        out.sprite(corner(0, 0, kDetailShadeZ, 0, 0, grey, grey, grey, 0x80), corner(w, h, kDetailShadeZ, 0, 0, grey, grey, grey, 0x80));
        out.cut();
    }
    const DetailText text = detailText(page, view, constants, [this](int32_t id) { return m_text.osdString(id); },
                                         [this](const std::string& line, float ratio) { return m_text.widthAt(line, ratio); });
    TextFrame glyphs;
    for (const DetailString& line : text.strings)
        m_text.putAt(line.text, line.x, line.y, line.colour[0], line.colour[1], line.colour[2], line.colour[3], line.ratio, glyphs);
    emitText(out, glyphs, "browser text");
    out.cut();
    return text;
}

Frame Chrome::frame(const ChromeState& state, const std::function<void(Frame&)>& cards) {
    Frame frame;
    background(frame, state);
    if (cards) cards(frame);
    overlay(frame, state);
    return frame;
}


}
