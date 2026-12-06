#include "Scene/Clock/Orbs.hpp"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Clock/ClockConstants.hpp"

namespace scene {

namespace {

constexpr uint32_t kDepthToSize = 0x36da1a93u;

// JS `(value < 0 ? value + (1 << by) - 1 : value) >> by`: a division by 2^by toward zero.
int32_t shift(int32_t value, int by) { return (value < 0 ? value + (1 << by) - 1 : value) >> by; }

int32_t imul(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

int32_t faded(const Ramp& ramp, int32_t alpha) { return ramp.length == 0 ? 0 : (ramp.counter * alpha) / ramp.length; }

}

// The orbit of orb k.
Mat4 Orbs::orbitMatrix(int k, int32_t hourHand, int32_t secondHand, float minuteTurn, float secondsTurn, float factor, float radius) {
    using M = Matrix;
    Mat4 m = M::rotateZ(M::rotateY(M::rotateZ(M::identity(), hourHand), secondHand), -0x8000);
    m = M::rotateY(m, s16(toInt(minuteTurn * factor)));
    m = M::rotateX(m, s16(toInt(static_cast<float>(k + 0x15) * secondsTurn)));
    m = M::move(m, 0, radius, 0);
    return M::rotateY(m, 0x2000);
}

// The orb part of HDD module_clock_22FE98.
std::array<OrbPlacement, kOrbCount> Orbs::step(OrbState& state, ClockState& clock, const ClockConstants& constants, const Mat4& view, const Mat4& screen) {
    using M = Matrix;
    std::array<OrbPlacement, kOrbCount> out{};
    std::array<int, kOrbCount> order{};

    const float seconds = static_cast<float>(clock.time.seconds) + clock.time.milliseconds / 1000.0f;
    const float minutes = static_cast<float>(clock.time.minutes) + seconds / 60.0f;
    const float secondsTurn = seconds * 65536.0f / 60.0f;
    const float minuteTurn = minutes * 65536.0f / 60.0f;
    const float fraction = clock.eased.fraction;
    const float radius = (fraction * 7.25f + 10.0f) * clock.scene.scale;
    clock.eased.fraction = (1.0f - clock.eased.progress - fraction) * constants.fractionEasing + fraction;

    int listed = 0;
    for (int k = 0; k < kOrbCount; ++k) {
        OrbPlacement& orb = out[k];
        orb.local = orbitMatrix(k, clock.eased.hourHand, clock.eased.secondHand, minuteTurn, secondsTurn, constants.minuteFactor, radius);
        orb.depthKey = M::apply(view, orb.local[3])[2];
        int at = 0;
        while (at < listed && orb.depthKey < out[order[at]].depthKey) ++at;
        for (int n = listed; n > at; --n) order[n] = order[n - 1];
        order[at] = k;
        ++listed;
    }

    for (int drawn = 0; drawn < kOrbCount; ++drawn) {
        const int k = order[drawn];
        OrbPlacement& orb = out[k];
        tickRamp(state.spriteFade);
        orb.fade = state.spriteFade.counter;

        Mat4 placed{};
        for (int r = 0; r < 4; ++r) placed[r] = M::apply(view, orb.local[r]);
        Vec4 centre = M::apply(screen, M::apply(placed, {0, 0, 0, 1}));
        const float q = 1.0f / centre[3];
        for (float& c : centre) c = c * q;
        const float cx = centre[0] - 2048.0f;
        const float cy = centre[1] - 2048.0f;
        const float cz = centre[2];

        OrbRing& ring = state.rings[k];
        float px = cx, py = cy;
        std::array<int32_t, 4> colour = constants.orbColour;
        const int32_t mode = clock.mode;
        if (constants.hasEntryData && (mode == 2 || mode == 3)) {
            const int32_t halfW = constants.width / 2, halfH = constants.height / 2;
            const int32_t weight = clock.overlayLevel;
            if ((mode == 2 && (constants.wide == 1 || k == 0)) || (mode == 3 && k == 0)) {
                const int32_t angle = s16(toInt(static_cast<float>(weight << 14) * 0.0078125f));
                const int32_t turn = s16(constants.orbRandom[static_cast<size_t>(k)]);
                const float rest = 1.0f - sin16(angle);
                const float dx = static_cast<float>(halfW) * cos16(turn) * rest;
                const float dy = static_cast<float>(halfH) * sin16(turn) * rest;
                if (mode == 2) {
                    px = px + dx;
                    py = py + dy;
                } else {
                    const float w = static_cast<float>(weight) * 0.0078125f;
                    py = py * w + dy * 1.5f;
                    px = px * w + dx * 1.5f;
                }
            }
            const bool own = mode == 2 || k == 0;
            const int32_t mine = own ? 128 - weight : 0, other = own ? weight : 128;
            const auto& base = constants.orbColours[static_cast<size_t>(mode == 3 ? 0 : k)];
            for (size_t i = 0; i < 4; ++i) colour[i] = (imul(base[i], mine) + imul(constants.orbColour[i], other)) >> 7;
        }
        const auto write = [&] { ring.entries[ring.head] = {px, py, cz, colour}; };
        write();
        ring.count += 1;
        if (ring.count == 3) {
            ring.count = 0;
            ring.head += 1;
            if (ring.head == kRingLength) {
                ring.head = 0;
                ring.full = 1;
            }
            write();
        }
    }
    return out;
}

// The trail (an antialiased line strip) and the two sprites, to the frame and to the refraction buffer.
void Orbs::draw(DrawList& out, const OrbState& state, const ClockConstants& constants, int k, const OrbPlacement& placed) {
    const int32_t halfW = constants.width / 2, halfH = constants.height / 2;
    const float cornerX = static_cast<float>((0x800 - (constants.width >> 1)) << 4);
    const float cornerY = static_cast<float>((0x800 - (constants.height >> 1)) << 4);
    const auto pixelX = [&](int32_t gs) { return (static_cast<float>(gs) - cornerX) * 0.0625f; };
    const auto pixelY = [&](int32_t gs) { return (static_cast<float>(gs) - cornerY) * 0.0625f; };

    const OrbRing& ring = state.rings[static_cast<size_t>(k)];
    Ramp fade = state.spriteFade;
    fade.counter = placed.fade;

    std::vector<Vertex> trail;
    const bool full = ring.full != 0;
    const int32_t points = full ? kRingLength - 1 : (ring.head > 1 ? ring.head - 1 : 0);
    trail.reserve(static_cast<size_t>(points));
    for (int32_t i = 0; i < points; ++i) {
        const OrbEntry& e = ring.entries[full ? (ring.head + 100 - i) % kRingLength : ring.head - i];
        const int32_t step = full ? i : (i * 50) / (ring.head - 1);
        int32_t t = toInt(128.0f - static_cast<float>(static_cast<double>(step) * 3.0));
        if (t < 0) t = 0;
        const int32_t red = shift(imul(shift(imul(shift(imul(imul(e.colour[0], t), t), 7), t), 7), t), 14);
        const int32_t green = shift(imul(imul(e.colour[1], t), t), 14);
        const int32_t blue = shift(imul(e.colour[2], t), 7);
        const float x = pixelX(toInt((e.x + 2048.0f) * 16.0f));
        const float y = pixelY(toInt((e.y + 2048.0f) * 16.0f));
        const float z = static_cast<float>(toInt(e.z * 16.0f)) * 0.0625f;
        const float r = static_cast<float>(red) / 255.0f;
        const float g = static_cast<float>(green) / 255.0f;
        const float b = static_cast<float>(blue) / 255.0f;
        const float a = static_cast<float>(t >> 1) / 128.0f;
        trail.push_back({x, y, depthOf(z), 0, 0, 1, byteOf(r, 255), byteOf(g, 255), byteOf(b, 255), byteOf(a, 128)});
    }

    const OrbEntry& head = ring.entries[ring.head];
    const float size = head.z * asFloat(kDepthToSize);
    const auto rect = [&](float factor, const std::array<int32_t, 4>& c) {
        const float hw = size * factor, hh = hw * 0.5f;
        const auto at = [&](float centre, float delta, int32_t middle) {
            return static_cast<float>(toInt((centre + delta + static_cast<float>(middle)) * 16.0f)) * 0.0625f;
        };
        const float r = static_cast<float>(c[0]) / 128.0f;
        const float g = static_cast<float>(c[1]) / 128.0f;
        const float b = static_cast<float>(c[2]) / 128.0f;
        const float a = static_cast<float>(c[3]) / 128.0f;
        const auto corner = [&](float x, float y, float u, float v) {
            return Vertex{x, y, depthOf(0), u * 64.0f, v * 64.0f, 1, byteOf(r, 128), byteOf(g, 128), byteOf(b, 128), byteOf(a, 128)};
        };
        return std::pair{corner(at(head.x, -hw, halfW), at(head.y, -hh, halfH), 0, 0), corner(at(head.x, hw, halfW), at(head.y, hh, halfH), 63.0f / 64.0f, 63.0f / 64.0f)};
    };
    const int32_t r = head.colour[0], g = head.colour[1], b = head.colour[2], a = head.colour[3];
    const int32_t shown = faded(fade, 0x80);
    const std::array<std::array<int32_t, 4>, 2> glow = {{{r, g, b, faded(fade, a)}, {r, g, b, shown}}};
    const std::array<std::array<int32_t, 4>, 2> disc = {{{0x80, 0x80, 0x80, shown}, {0xff, 0xff, 0xff, shown}}};

    const std::string name = out.names() ? "orb " + std::to_string(k) : std::string();
    const auto label = [&](const char* suffix) { return out.names() ? name + suffix : std::string(); };
    for (size_t s = 0; s < 2; ++s) {
        const TargetName target = s == 0 ? TargetName::Display : TargetName::RefractionSource;
        out.state({label(" trail"), target, PassTopology::Lines, withState(Material{}, BlendOp::Add, DepthTest::Greater), true, true});
        out.lineStrip(trail);
        const auto sprite = [&](const char* what, int32_t texture, const std::array<int32_t, 4>& colour) {
            out.state({label(what), target, PassTopology::Sprites, withState(fromTexture(texture, CoordinateKind::Texel, Sampling::Clamp), BlendOp::Add, DepthTest::Always), false, true});
            const auto corners = rect(texture == 7 ? 30.0f : 4.5f, colour);
            out.sprite(corners.first, corners.second);
        };
        sprite(" glow", 7, glow[s]);
        sprite(" disc", 6, disc[s]);
    }
}

}
