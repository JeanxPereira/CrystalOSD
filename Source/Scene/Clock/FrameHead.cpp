#include "Scene/Clock/FrameHead.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Clock/ClockConstants.hpp"

namespace scene {

namespace {

constexpr int32_t kBlurY = 0x954, kStretchY = 0x95c;

uint64_t wide(int32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(v)); }

struct Origin {
    float x, y;
};

Origin originOf(int32_t width, int32_t height) { return {static_cast<float>(0x800 - (width >> 1)), static_cast<float>(0x800 - (height >> 1))}; }
Origin originOf(const ClockConstants& k) { return originOf(k.width, k.height); }

// The channels ORed unmasked, as the OSD writes them: a channel over 255 spills into the next one.
uint32_t packedColour(int32_t r, int32_t g, int32_t b, int32_t a) {
    return static_cast<uint32_t>(r) | (static_cast<uint32_t>(g) << 8) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(a) << 24);
}

void paint(Vertex& v, uint32_t colour) {
    v.r = static_cast<uint8_t>(colour & 0xff);
    v.g = static_cast<uint8_t>((colour >> 8) & 0xff);
    v.b = static_cast<uint8_t>((colour >> 16) & 0xff);
    v.a = static_cast<uint8_t>(colour >> 24);
}

// x, y in 1/16 pixel of the GS space as 16-bit fields and z as the 24-bit field of one XYZ word.
Vertex fixedVertex(const Origin& origin, int32_t x, int32_t y, int32_t z) {
    const uint64_t word = wide(x) | (wide(y) << 16) | (wide(z) << 32);
    Vertex v;
    v.x = static_cast<float>(word & 0xffff) / 16.0f - origin.x;
    v.y = static_cast<float>((word >> 16) & 0xffff) / 16.0f - origin.y;
    v.z = static_cast<uint32_t>(word >> 32) & 0xffffff;
    return v;
}

Material sourced(TargetName source, bool colourOnly, BlendOp blend, int32_t width, int32_t height) {
    return withState(fromTarget(source, colourOnly, width, height), blend, DepthTest::Always);
}

Material flat(BlendOp blend) { return withState(Material{}, blend, DepthTest::Always); }

void rectangle(DrawList& out, const Rect& r, const ClockConstants& k, const char* name, TargetName target, const Material& material) {
    drawRect(out, {r, name, target, material}, k.width, k.height);
}

// Shrink into work buffer 1, stretch back.
void blurTrips(DrawList& out, HeadState& s, const ClockConstants& screen, int64_t trips, const char* name) {
    for (int64_t k = 0; k < trips; ++k) {
        const int32_t x = blurShrinkX(screen.width) - 0x20 * static_cast<int32_t>(k);
        s.blur.x1 = x;
        s.blur.y1 = kBlurY - 0x10 * static_cast<int32_t>(k);
        s.blur.u1 = (screen.width << 4) + 8;
        s.blur.v1 = ((screen.height - 1) << 4) + 8;
        rectangle(out, s.blur, screen, name, TargetName::Work, sourced(TargetName::Display, true, BlendOp::AlphaOver, screen.width, screen.height));
        s.blur.x1 = screen.width << 4;
        s.blur.y1 = (screen.height - 1) << 4;
        s.blur.u1 = x + 8;
        s.blur.v1 = kStretchY - 0x10 * static_cast<int32_t>(k);
        rectangle(out, s.blur, screen, name, TargetName::Display, sourced(TargetName::Work, false, BlendOp::AlphaOver, screen.width, screen.height));
    }
}

// HDD func_00236230: what is bound, over the whole target.
void copy(DrawList& out, HeadState& s, const ClockConstants& k, TargetName target) {
    s.copy.x1 = k.width << 4;
    s.copy.y1 = k.height << 4;
    s.copy.u1 = (k.width << 4) + 8;
    s.copy.v1 = (k.height << 4) + 8;
    s.copy.blend = 0;
    rectangle(out, s.copy, k, "copy", target, sourced(TargetName::Display, true, BlendOp::AlphaOver, k.width, k.height));
}

std::pair<Vec4, float> project(const Mat4& screen, const Vec4& v) {
    Vec4 p = Matrix::apply(screen, v);
    const float q = 1.0f / p[3];
    for (float& c : p) c = c * q;
    return {p, q};
}

// 33 ring pairs, those in view kept, and the closing pair.
void strip(DrawList& out, const Mat4& view, const Mat4& screen, int32_t angle0, int32_t angle1, int32_t counter, const std::array<int32_t, 3>& greys, const TubeConstants& K,
           const Origin& origin) {
    using M = Matrix;
    const int32_t a = s16(angle0), b = s16(angle1);
    const Vec4 P0{K.radius * sin16(a), K.radius * cos16(a), 0, 1};
    const Vec4 P1{K.radius * sin16(b), K.radius * cos16(b), 0, 1};
    const float u0 = static_cast<float>(angle0) / K.turn, u1 = static_cast<float>(angle1) / K.turn;
    const int32_t lightA = toInt((cos16(a) + 1.0f) * 10.0f), lightB = toInt((cos16(b) + 1.0f) * 10.0f);
    std::vector<Vertex>& vertices = out.scratch();
    vertices.reserve(68);
    const auto put = [&](const Vec4& at, int32_t red, int32_t green, int32_t blue, float s, float t, float q) {
        Vertex v = fixedVertex(origin, toInt(at[0] * 16.0f), toInt(at[1] * 16.0f), toInt(at[2] * 16.0f));
        v.u = s;
        v.v = t;
        v.q = q;
        paint(v, packedColour(red, green, blue, 0x40));
        vertices.push_back(v);
    };
    const float scrolled = static_cast<float>(counter % 5000);
    auto outside = [](float x) { return std::fabs(x - 2000.0f) > 1000.0f; };
    for (int32_t i = 0; i <= 32; ++i) {
        const float v = static_cast<float>(i) * 0.03125f + scrolled * K.scroll;
        const float wobble = sin16(static_cast<int32_t>(static_cast<uint32_t>(counter) * 100u + static_cast<uint32_t>(i * 0x1400))) * K.ripple + 1.0f;
        const int32_t n = 32 - i;
        const int32_t fall = (n * n * n) >> 10;
        const int32_t c1 = greys[0] + ((0xe6 * fall) >> 5), c2 = greys[1] + ((0x104 * fall) >> 5), c3 = greys[2] + ((0x104 * fall) >> 5);
        const float z = static_cast<float>(i * 0x4e2 - 0x9c4);
        const Vec4 V0 = M::apply(view, {P0[0] * wobble, P0[1] * wobble, z, P0[3]});
        const Vec4 V1 = M::apply(view, {P1[0] * wobble, P1[1] * wobble, z, P1[3]});
        if (V0[2] < K.near || V1[2] < K.near) continue;
        const auto [S0, q0] = project(screen, V0);
        const auto [S1, q1] = project(screen, V1);
        if (outside(S0[0]) || outside(S1[0]) || outside(S0[1]) || outside(S1[1])) continue;
        put(S0, c1 + lightA, c2 + lightA, c3 + lightA, u0 * 3.0f * q0, v * 3.0f * q0, q0);
        put(S1, c1 + lightB, c2 + lightB, c3 + lightB, u1 * 3.0f * q1, v * 3.0f * q1, q1);
    }
    const float vEnd = scrolled * K.scrollEnd + 1.0f;
    const auto [E0, e0] = project(screen, M::apply(view, {0, 0, K.far, 1}));
    const auto [E1, e1] = project(screen, M::apply(view, {0, 0, K.far, 1}));
    put(E0, greys[0], greys[1], greys[2], static_cast<float>(angle0) / K.turnEnd * 3.0f * e0, vEnd * 3.0f * e0, e0);
    put(E1, greys[0], greys[1], greys[2], static_cast<float>(angle1) / K.turnEnd * 3.0f * e1, vEnd * 3.0f * e1, e0);
    Material m = fromTexture(1, CoordinateKind::Projective, Sampling::Repeat);
    m.blend = BlendOp::Opaque;
    m.depthTest = DepthTest::GreaterEqual;
    m.gouraud = true;
    out.state({out.names() ? "background" : "", TargetName::Display, PassTopology::Triangles, m, false});
    out.strip(vertices);
}

// HDD func_00233D00: the vignette's sixteen sector draws (its PRIM packet draws nothing); the sectors continue one strip.
void vignette(DrawList& out, const RingRecord& r, const ClockConstants& k) {
    const int32_t left = (0x800 - (k.width >> 1)) << 4, top = (0x800 - (k.height >> 1)) << 4;
    auto X = [&](int32_t angle, float scale) {
        return toInt(static_cast<float>(r.cx) + sin16(angle) * static_cast<float>(r.rx) * scale + static_cast<float>(left));
    };
    auto Y = [&](int32_t angle, float scale) {
        return toInt(static_cast<float>(r.cy) + cos16(angle) * static_cast<float>(r.ry) * scale + static_cast<float>(top));
    };
    auto clamp = [](int32_t value, int32_t low, int32_t high) { return value < low ? low : high < value ? high : value; };
    const Origin origin = originOf(k);
    std::vector<Vertex>& sectors = out.scratch();
    sectors.reserve(96);
    auto put = [&](int32_t alpha, int32_t x, int32_t y) {
        Vertex v = fixedVertex(origin, x, y, r.z);
        paint(v, packedColour(0, 0, 0, alpha));
        sectors.push_back(v);
    };
    for (int32_t angle = 0; angle <= 0xffff; angle += 0x1000) {
        const int32_t next = angle + 0x1000;
        put(0, X(angle, 1.0f), Y(angle, 1.0f));
        put(0, X(next, 1.0f), Y(next, 1.0f));
        put(r.alpha, X(angle, 1.5f), Y(angle, 1.5f));
        put(r.alpha, X(next, 1.5f), Y(next, 1.5f));
        put(r.alpha, clamp(X(angle, 10.0f), left, left + (k.width << 4)), clamp(Y(angle, 10.0f), top, top + (k.height << 4)));
        put(r.alpha, clamp(X(next, 10.0f), left, left + (k.width << 4)), clamp(Y(next, 10.0f), top, top + (k.height << 4)));
    }
    Material m = flat(BlendOp::AlphaOver);
    m.depthTest = DepthTest::GreaterEqual;
    m.gouraud = true;
    out.state({out.names() ? "vignette" : "", TargetName::Display, PassTopology::Triangles, m, false});
    out.strip(sectors);
}

}

// HDD func_00233770: the two packets of a rectangle record, nothing masked.
void drawRect(DrawList& out, const RectDraw& d, int32_t width, int32_t height) {
    const Rect& r = d.record;
    const uint32_t prim = (static_cast<uint32_t>(r.textured) << 4 | 0x100 | static_cast<uint32_t>(r.blend) << 6 | 6) & 0x7ff;
    const bool textured = prim & 0x10, blended = prim & 0x40;
    Material m = textured ? d.material : Material{};
    m.blend = blended ? d.material.blend : BlendOp::Opaque;
    out.state({out.names() ? d.name : std::string(), d.target, PassTopology::Sprites, m, false});
    const int32_t ox = (0x800 - (width >> 1)) << 4, oy = (0x800 - (height >> 1)) << 4;
    const Origin origin = originOf(width, height);
    const uint32_t colour = packedColour(r.colour[0], r.colour[1], r.colour[2], r.colour[3]);
    const auto corner = [&](int32_t x, int32_t y, int32_t u, int32_t v) {
        Vertex p = fixedVertex(origin, x + ox, y + oy, r.z);
        const uint32_t uv = static_cast<uint32_t>(u) | (static_cast<uint32_t>(v) << 16);
        p.u = static_cast<float>(uv & 0xffff) / 16.0f;
        p.v = static_cast<float>(uv >> 16) / 16.0f;
        paint(p, colour);
        return p;
    };
    out.sprite(corner(r.x0, r.y0, r.u0, r.v0), corner(r.x1, r.y1, r.u1, r.v1));
}

// HDD module_clock_226000 and module_clock_233338.
void FrameHead::head(DrawList& out, const ClockState& clock, const ClockConstants& k, const Mat4& view, const Mat4& screen) {
    HeadState& s = m_state;
    s.tint.x1 = k.width << 4;
    s.tint.y1 = k.height << 4;
    s.tint.u1 = (k.width << 4) + 8;
    s.tint.v1 = (k.height << 4) + 8;

    tickRamp(s.greyRamp);
    if (s.greyRamp.state != 0) {
        const int32_t grey = s.greyRamp.counter * 0x28 / s.greyRamp.length;
        s.greys = {grey, grey, grey};
    }
    if (clock.mode == 0) {
        const Origin origin = originOf(k);
        for (int32_t angle = 0; angle <= 0xffff; angle += 0x1000) strip(out, view, screen, angle, angle + 0x1000, clock.counter, s.greys, k.tube, origin);
    }

    const uint32_t level = static_cast<uint32_t>(clock.level);
    const int64_t trips = level < 6 ? static_cast<int64_t>(level) : 10 - static_cast<int64_t>(level);
    blurTrips(out, s, k, trips, "blur");
    copy(out, s, k, TargetName::RefractionSource);
    copy(out, s, k, TargetName::Work);
    rectangle(out, s.tint, k, "tint", TargetName::Display, sourced(TargetName::RefractionSource, false, BlendOp::Add, k.width, k.height));
}

// HDD module_clock_234E70: the vignette ramp, the vignette in mode 0, then the fade.
void FrameHead::overlay(DrawList& out, const ClockState& clock, const ClockConstants& k) {
    HeadState& s = m_state;
    tickRamp(s.vignetteRamp);
    if (clock.mode == 0) {
        s.ring.alpha = s.vignetteRamp.length != 0 ? s.vignetteRamp.counter * 0x80 / s.vignetteRamp.length : 0;
        s.ring.cx = 0x10a0 + (layoutLeft(k.width) << 4);
        s.ring.cy = (k.height / 2) << 4;
        if (s.vignetteRamp.state != 0) vignette(out, s.ring, k);
    }
    s.fade.colour[3] = 0x80 - clock.overlayLevel;
    rectangle(out, s.fade, k, "fade", TargetName::Display, flat(BlendOp::AlphaOver));
}

// HDD module_clock_232438: level - 5 more trips from level 5 up.
void FrameHead::tripsAfter(DrawList& out, const ClockState& clock, const ClockConstants& k) {
    const uint32_t level = static_cast<uint32_t>(clock.level);
    if (level >= 5) blurTrips(out, m_state, k, static_cast<int64_t>(level) - 5, "blur after");
}

// HDD func_002262C8 / func_00226158: the two letterbox bars when item 0 is 0 or 2.
void FrameHead::bars(DrawList& out, const ClockState& clock, const ClockConstants& k, int32_t item0) {
    HeadState& s = m_state;
    if (item0 != 0 && item0 != 2) return;
    s.bars.x1 = k.width << 4;
    const float picture = static_cast<float>(k.width) / clock.proportions.ax * 0.0625f * 9.0f * clock.proportions.ay;
    const float margin = std::max((static_cast<float>(k.height) - picture) * 0.5f, 0.0f);
    s.bars.y0 = 0;
    s.bars.y1 = toInt(margin * 16.0f);
    rectangle(out, s.bars, k, "bars", TargetName::Display, flat(BlendOp::AlphaOver));
    s.bars.y0 = toInt((static_cast<float>(k.height) - margin) * 16.0f);
    s.bars.y1 = k.height << 4;
    rectangle(out, s.bars, k, "bars", TargetName::Display, flat(BlendOp::AlphaOver));
}

// HDD func_00226A88: two pixels at the right edge.
void FrameHead::column(DrawList& out, const ClockConstants& k) {
    HeadState& s = m_state;
    s.column.x0 = (k.width << 4) - 0x28;
    s.column.y0 = 0;
    s.column.x1 = (k.width << 4) - 8;
    s.column.y1 = k.height << 4;
    rectangle(out, s.column, k, "column", TargetName::Display, flat(BlendOp::AlphaOver));
}

}
