#include "Scene/Browser/Chrome.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include "Scene/Browser/Dialog.hpp"

namespace scene::browser {

namespace {

constexpr uint32_t kBlendTable = 0x002bcfc0;
constexpr uint32_t kTileTable = 0x00366148;
constexpr uint32_t kGuideX = 0x002bd2e0;
constexpr int32_t kGuideSheet = 3;
constexpr int32_t kBackgroundSheet = 7;
constexpr int32_t kGuideTop = 0xc9 - 2;
constexpr float kTitleRatio = 0.77f;
constexpr float kRightTitleRatio = 0.8f;
constexpr uint32_t kSaveTitleRatios = 0x2bd140;
constexpr uint32_t kSaveTitleScale = 0x36fda4;
constexpr uint32_t kSaveLineScale = 0x36fdb4;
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

Blend blendOf(const ProgramImage& program, int32_t mode, int32_t fix = -1) {
    const uint32_t at = kBlendTable + 0x30u * static_cast<uint32_t>(mode);
    const int32_t a = program.integer(at), b = program.integer(at + 8), c = program.integer(at + 0x10), d = program.integer(at + 0x18);
    const int32_t table = program.integer(at + 0x20);
    const uint8_t constant = static_cast<uint8_t>(fix >= 0 ? fix : table);
    if (a == 0 && b == 1 && c == 0 && d == 1) return {BlendOp::AlphaOver, 0};
    if (a == 0 && b == 1 && c == 2 && d == 1) return {BlendOp::FixedOver, constant};
    if (a == 0 && b == 2 && c == 2 && d == 1) return {BlendOp::FixedAdd, constant};
    if (a == 2 && b == 0 && c == 2 && d == 1) return {BlendOp::SubtractFixed, constant};
    if (a == 2 && b == 0 && c == 0 && d == 1) return {BlendOp::Subtract, 0};
    throw std::runtime_error("browser chrome: blend mode " + std::to_string(mode) + " is not one the page uses");
}

class Emitter {
public:
    explicit Emitter(Frame& frame) : m_frame(frame) {}

    void use(const char* name, PassTopology topology, Material material) {
        m_name = name;
        m_topology = topology;
        m_material = material;
    }
    void cut() { m_cut = true; }

    void sprite(Vertex first, const Vertex& second) {
        first.z = second.z;
        first.r = second.r, first.g = second.g, first.b = second.b, first.a = second.a;
        put({first, second});
    }
    void triangles(const std::vector<Vertex>& strip) {
        for (size_t i = 0; i + 2 < strip.size(); ++i) put({strip[i], strip[i + 1], strip[i + 2]});
    }
    void fan(const std::vector<Vertex>& v) {
        for (size_t i = 1; i + 1 < v.size(); ++i) put({v[0], v[i], v[i + 1]});
    }

private:
    void put(std::vector<Vertex> primitive) {
        Pass* last = m_frame.passes.empty() ? nullptr : &m_frame.passes.back();
        if (!last || m_cut || last->topology != m_topology || !(last->material == m_material)) {
            Pass pass;
            pass.name = m_name;
            pass.topology = m_topology;
            pass.material = m_material;
            pass.halfLine = true;
            m_frame.passes.push_back(std::move(pass));
            last = &m_frame.passes.back();
            m_cut = false;
        }
        last->vertices.insert(last->vertices.end(), primitive.begin(), primitive.end());
    }

    Frame& m_frame;
    const char* m_name = "";
    PassTopology m_topology = PassTopology::Sprites;
    Material m_material;
    bool m_cut = false;
};

Vertex corner(float x, float y, uint32_t z, float u, float v, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return {x, y, z, u, v, 1, r, g, b, a};
}

void emitText(Emitter& out, const TextFrame& text) {
    for (const TextDraw& d : text.draws) {
        if (d.kind != TextDraw::Kind::Glyph) continue;
        Material m;
        m.source = SourceKind::Texture;
        m.texture = kGlyphTexture + d.layout;
        m.coordinates = CoordinateKind::Projective;
        m.sampling = Sampling::ClampToRegion;
        m.bilinear = true;
        m.region = d.glyph.region;
        m.blend = BlendOp::AlphaOver;
        m.gouraud = true;
        out.use("browser text", PassTopology::Triangles, m);
        std::vector<Vertex> fan;
        for (const GlyphVertex& g : d.glyph.fan) fan.push_back({g.x, g.y, 0, g.s, g.t, g.q, g.colour[0], g.colour[1], g.colour[2], g.colour[3]});
        out.fan(fan);
    }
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

}

template <class A>
Chrome<A>::Chrome(std::shared_ptr<const ProgramImage> program, Text<A>& text) : m_program(std::move(program)), m_text(text) {}

template <class A>
int32_t Chrome<A>::titleAlpha(int32_t c) {
    return c < 0xb ? 0 : ((c - 0xa) * 0x80 - (c - 0xa)) / (0x1a - 0xa);
}

template <class A>
int32_t Chrome<A>::guideAlpha(int32_t counter) {
    return std::min(counter * 8, 0x80);
}

template <class A>
void Chrome<A>::background(Frame& frame, const ChromeState& s) {
    frame.width = s.width;
    frame.height = s.height;
    frame.field = s.field;
    frame.displayIndex = s.displayIndex;
    frame.textureSet = TextureSet::Browser;
    m_text.beginFrame(s.width, s.height);
    Emitter out(frame);
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);

    out.use("browser clear", PassTopology::Sprites, flat({BlendOp::Opaque, 0}));
    out.sprite(corner(-2, 0, 0, 0, 0, 0, 0, 0, 0x80), corner(w - 2, h, 0, 0, 0, 0, 0, 0, 0x80));

    Material gradient = flat({BlendOp::Opaque, 0});
    gradient.gouraud = true;
    out.use("browser gradient", PassTopology::Triangles, gradient);
    const std::array<std::array<uint8_t, 3>, 4> colours{{{0xac, 0xac, 0xac}, {0x52, 0x52, 0x48}, {0x7a, 0x7a, 0x7a}, {0x2a, 0x2a, 0x20}}};
    const std::array<std::array<float, 2>, 4> where{{{0, 0}, {w, 0}, {0, h}, {w, h}}};
    std::vector<Vertex> strip;
    for (size_t i = 0; i < 4; ++i) strip.push_back(corner(where[i][0], where[i][1], 4, 0, 0, colours[i][0], colours[i][1], colours[i][2], 0x80));
    out.triangles(strip);

    const int32_t c = s.fadeCounter;
    if (c == 0) return;
    const int32_t layers = ((c < 0 ? c + 3 : c) >> 2) + 4;
    for (int32_t k = 0; k < 8; ++k) {
        const Blend blend = blendOf(*m_program, k < layers ? 6 : 7, 0x80);
        out.use("browser tiles", PassTopology::Sprites, textured(kBackgroundSheet, false, blend));
        const float offset = static_cast<float>(m_program->integer(kTileTable + 4u * static_cast<uint32_t>(k)) + 8) / 16.0f;
        for (int32_t row = 0; row < 4; ++row)
            for (int32_t col = 0; col < 10; ++col) {
                const float x = static_cast<float>(col * 64) + offset, y = static_cast<float>(row * 64) + offset;
                out.sprite(corner(x, y, 5, 0, 0, 0x80, 0x80, 0x80, 0x80), corner(x + 64, y + 64, 5, 63, 63, 0x80, 0x80, 0x80, 0x80));
            }
    }
}

// HDD OSD 0x257370 and 0x24D4C0..0x24D4F0: the first ratio of 0x2BD140[2..7] under which both lines measure less than
// the area (width / 2 + 8 to width - 24), each line right-aligned at y 31 and 45, scaled by 0x36FDA4 (0x36FDB4 for
// kinds 0x11 and 0x12) on PAL.
template <class A>
void Chrome<A>::saveTitle(const RightSaveTitle& title, const ChromeState& s, TextFrame& text) {
    const int32_t areaX = s.width / 2 + 8;
    const int32_t areaW = s.width - 24 - areaX;
    float ratio = 1.0f;
    for (uint32_t i = 2; i < 8; ++i) {
        ratio = m_program->single(kSaveTitleRatios + 4 * i);
        if (m_text.widthAt(title.first, ratio) < areaW && m_text.widthAt(title.second, ratio) < areaW) break;
    }
    const float scale = m_program->single(title.line ? kSaveLineScale : kSaveTitleScale);
    const std::array<const std::string*, 2> lines{&title.first, &title.second};
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i]->empty()) continue;
        const int32_t y = s.pal ? A::toInt(A::mul(static_cast<float>(kSaveTitleRows[i]), scale)) : kSaveTitleRows[i];
        const int32_t wide = m_text.widthAt(*lines[i], ratio);
        m_text.putAt(*lines[i], areaX + areaW - wide, y, 0x6e, 0x6e, 0, title.alpha, ratio, text);
    }
}

template <class A>
void Chrome<A>::overlay(Frame& frame, const ChromeState& s) {
    Emitter out(frame);
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
    out.cut();

    {
        TextFrame text;
        m_text.putAt(s.leftTitle, 24, kTitleY, 0x60, 0x60, 0x60, titleAlpha(s.pageFade), kTitleRatio, text);
        if (!s.rightTitle.empty()) {
            const int32_t width = m_text.widthAt(s.rightTitle, kRightTitleRatio);
            m_text.putAt(s.rightTitle, s.width - 24 - width, kTitleY, 0x6e, 0x6e, 0, 0x80, kRightTitleRatio, text);
        }
        if (s.saveTitle) saveTitle(*s.saveTitle, s, text);
        emitText(out, text);
        out.cut();
    }

    if (s.dialogCount > 0 && s.dialogKind == 0) {
        const int32_t length = dialogLength(s.pal);
        const int32_t n = std::min(s.dialogCount, length);
        const Blend panel = blendOf(*m_program, 3, n * 0x54 / length);
        out.use("browser dialog panel", PassTopology::Sprites, flat(panel));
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
            m_text.putAt(lines[i], s.width / 2 - width / 2, y, 0x60, 0x60, 0x60, alpha, kDialogRatio, text);
        }
        emitText(out, text);
        out.cut();
    }

    {
        const float band = s.pal ? 0x20 : 0x1c;
        out.use("browser bands", PassTopology::Sprites, flat({BlendOp::Opaque, 0}));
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
            if (slot.slot == 3) x = s.width - m_text.widthAt(slot.label, kGuideRatio) - 0x34;
            else x = m_program->integer(kGuideX + 16u * static_cast<uint32_t>(row) + 4u * static_cast<uint32_t>(picture));
            TextFrame text;
            m_text.putAt(slot.label, x + 0x1c, kGuideLabelY, 0x60, 0x60, 0x60, alpha, kGuideRatio, text);
            emitText(out, text);
            out.use("browser guide picture", PassTopology::Sprites, textured(kGuideSheet, true, blendOf(*m_program, 1)));
            const float u = picture >= 2 ? 32.5f : 0.5f, v = picture == 1 || picture == 2 ? 32.5f : 0.5f;
            const float fx = static_cast<float>(x), fy = static_cast<float>(kGuideTop) + 0.5f;
            const uint8_t a = static_cast<uint8_t>(alpha);
            out.sprite(corner(fx, fy, 8, u, v, 0x80, 0x80, 0x80, a), corner(fx + 24, fy + 12, 8, u + 31, v + 31, 0x80, 0x80, 0x80, a));
            out.cut();
        }
    }

    if (s.fadeAlpha >= 0) {
        out.use("browser fade", PassTopology::Sprites, flat(blendOf(*m_program, 1)));
        const uint8_t a = static_cast<uint8_t>(s.fadeAlpha);
        out.sprite(corner(0, 0, 0xfffff, 0, 0, 0, 0, 0, a), corner(w, h, 0xffffd, 0, 0, 0, 0, 0, a));
    }
    m_text.assignGlyphs(frame);
}

template <class A>
DetailText Chrome<A>::detail(Frame& frame, const ChromeState& s, const DetailPage& page, const DetailView& view, const DetailConstants& constants) {
    Emitter out(frame);
    out.cut();
    const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
    if (page.kind != 0) {
        Material gradient = flat(blendOf(*m_program, 3, detailBlend(view.count, page.transparency, view.pal)));
        gradient.gouraud = true;
        out.use("browser detail gradient", PassTopology::Triangles, gradient);
        const std::array<std::array<float, 2>, 4> where{{{0, 0}, {w, 0}, {0, h}, {w, h}}};
        std::vector<Vertex> strip;
        for (size_t i = 0; i < 4; ++i) {
            const auto colour = [&](size_t k) { return static_cast<uint8_t>(page.colours[4 * i + k]); };
            strip.push_back(corner(where[i][0], where[i][1], kDetailGradientZ, 0, 0, colour(0), colour(1), colour(2), 0x80));
        }
        out.triangles(strip);
        out.cut();
    }
    if (view.shade != 0) {
        out.use("browser detail shade", PassTopology::Sprites, flat(blendOf(*m_program, 2)));
        const auto grey = static_cast<uint8_t>(4 * view.shade);
        out.sprite(corner(0, 0, kDetailShadeZ, 0, 0, grey, grey, grey, 0x80), corner(w, h, kDetailShadeZ, 0, 0, grey, grey, grey, 0x80));
        out.cut();
    }
    const DetailText text = detailText<A>(page, view, constants, [this](int32_t id) { return m_text.osdString(id); },
                                         [this](const std::string& line, float ratio) { return m_text.widthAt(line, ratio); });
    TextFrame glyphs;
    for (const DetailString& line : text.strings)
        m_text.putAt(line.text, line.x, line.y, line.colour[0], line.colour[1], line.colour[2], line.colour[3], line.ratio, glyphs);
    emitText(out, glyphs);
    out.cut();
    return text;
}

template <class A>
Frame Chrome<A>::frame(const ChromeState& state, const std::function<void(Frame&)>& cards) {
    Frame frame;
    background(frame, state);
    if (cards) cards(frame);
    overlay(frame, state);
    return frame;
}

#ifndef SCENE_NATIVE_ONLY
template class Chrome<EeArithmetic>;
#endif
template class Chrome<NativeArithmetic>;

}
