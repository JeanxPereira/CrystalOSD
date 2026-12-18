#include "Scene/Menus/Cubes.hpp"

#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "Scene/Clock/MeshDraws.hpp"

namespace scene {

namespace {

constexpr int32_t kStep = 3000;
constexpr int32_t kTurn = 60 * kStep;

// X mod m in 0..m-1.
int32_t wrap(int32_t x, int32_t m) {
    const int32_t lifted = x >= 0 ? x : x + 1 - m;
    return x - (lifted - (lifted % m));
}

// HDD module_clock_230600: A and B mixed with weight w of 128, cut toward zero.
Colour mix(const Colour& a, const Colour& b, int32_t w) {
    Colour out{};
    for (size_t i = 0; i < 4; ++i) {
        const int32_t sum = a[i] * w + b[i] * (128 - w);
        out[i] = (sum > -1 ? sum : sum + 127) >> 7;
    }
    return out;
}

// HDD module_clock_230550: the list position moving to its target, and the pulse dying down.
void ringStep(CubeState& c) {
    CubeList& l = c.list;
    const int32_t left = l.left;
    int32_t speed = l.speed, move;
    if (!(speed < std::abs(left))) {
        move = left;
        speed = 0;
    } else {
        const int32_t slower = speed - l.slowing;
        move = left > -1 ? speed : -speed;
        speed = slower > 0 ? slower : 1;
    }
    l.speed = speed;
    l.left = left - move;
    l.position = wrap(l.position + move, kTurn);
    l.pulse = l.pulse * c.constants[1];
}

// HDD module_clock_2306B0: the record's scale and matrix for a list place. The fourth word of the position is 0.
void place(CubeState& c, int32_t index, int32_t position, float scale, int32_t spin) {
    using M = Matrix;
    RodRecord& record = c.record;
    const float size = index == c.list.pulsed ? scale + c.list.pulse : scale;
    record.sx = record.sy = record.sz = size;
    const std::array<float, 6>& k = c.constants;
    const float raw = static_cast<float>(wrap(index * kStep - position, kTurn)) * k[2] / k[3] + k[4];
    const float turns = std::floor((raw - k[5]) / k[2]);
    const float angle = raw - turns * k[2];
    const Vec4 at{(index & 1 ? 60.0f : 70.0f) + -80.0f, std::cos(angle) * 60.0f + 0.0f, 47.5f, 0.0f};
    Mat4 moved = M::identity();
    moved[3] = M::apply(moved, at);
    const int32_t turn = s16(spin + index * 7000);
    record.local = M::rotateZ(M::rotateY(M::rotateX(moved, turn), turn), turn);
}

constexpr size_t kExpectedDraws = 96;

// The state of each send. The refracted sends smooth their edges face by face in the shader (see rodMaterial), so theirs is
// Opaque. The far faces
// sample the frame (gs.frameTexture) into the work buffer, the near ones the work buffer into the refraction buffer;
// the grain sends add with an offset and subtract without; the layer's reflection is clock texture 5.
DrawState cubeHeader(CubeSend send, bool edge, int32_t width, int32_t height) {
    const BlendOp bent = edge ? BlendOp::AlphaOver : BlendOp::Opaque;
    const Material grain = fromTexture(2, CoordinateKind::Projective, Sampling::Repeat);
    switch (send) {
    case CubeSend::RefractedFar:
        return {"cube refracted far", TargetName::Work, PassTopology::Triangles, withState(fromTarget(TargetName::Display, true, width, height), bent, DepthTest::Always), edge};
    case CubeSend::GrainOffsetFar:
        return {"cube grain offset far", TargetName::Work, PassTopology::Triangles, withState(grain, BlendOp::Add, DepthTest::GreaterEqual), false};
    case CubeSend::GrainPlainFar:
        return {"cube grain plain far", TargetName::Work, PassTopology::Triangles, withState(grain, BlendOp::Subtract, DepthTest::GreaterEqual), false};
    case CubeSend::EdgeColour:
        return {"cube edge colour", TargetName::RefractionSource, PassTopology::Triangles, withState(Material{}, BlendOp::AlphaOver, DepthTest::Always), true};
    case CubeSend::Depth:
        return {"cube depth", TargetName::RefractionSource, PassTopology::Triangles, withState(Material{}, BlendOp::Add, DepthTest::GreaterEqual), true};
    case CubeSend::RefractedNear:
        return {"cube refracted near", TargetName::RefractionSource, PassTopology::Triangles, withState(fromTarget(TargetName::Work, false, width, height), bent, DepthTest::Always), edge};
    case CubeSend::GrainOffsetNear:
        return {"cube grain offset near", TargetName::RefractionSource, PassTopology::Triangles, withState(grain, BlendOp::Add, DepthTest::GreaterEqual), false};
    case CubeSend::GrainPlainNear:
        return {"cube grain plain near", TargetName::RefractionSource, PassTopology::Triangles, withState(grain, BlendOp::Subtract, DepthTest::GreaterEqual), false};
    case CubeSend::LayerReflection:
        return {"cube layer reflection", TargetName::Work, PassTopology::Triangles, withState(fromTexture(5, CoordinateKind::Texel, Sampling::Clamp), bent, DepthTest::Always), edge};
    case CubeSend::LayerAlpha:
        return {"cube layer alpha", TargetName::Work, PassTopology::Triangles, withState(Material{}, BlendOp::Add, DepthTest::GreaterEqual), edge};
    case CubeSend::LayerClear:
    case CubeSend::HalfBuffer:
    case CubeSend::Added:
    case CubeSend::ChainShrink:
    case CubeSend::ChainStretch:
    case CubeSend::ToDisplay:
        break;
    }
    throw std::runtime_error("a cube send that is not a face send");
}

void emitCubes(DrawList& out, const std::vector<CubeDraw>& draws, int32_t width, int32_t height) {
    for (const CubeDraw& d : draws) {
        if (d.send == CubeSend::LayerClear) {
            out.clear(out.names() ? "cubes layer clear" : "", TargetName::Work, d.clear, width, height);
        } else if (d.rectangle) {
            drawRect(out, *d.rectangle, width, height);
        } else {
            out.mesh(cubeHeader(d.send, d.edge, width, height), *d.mesh);
        }
    }
}

struct CubePass {
    CubeState& c;
    const Mat4& view;
    const Mat4& screen;
    const CubeFrameInputs& input;
    MeshDraws meshes;
    std::vector<CubeDraw>& out;

    void push(CubeSend send, bool edge, const MeshDraw& draw) {
        CubeDraw d;
        d.send = send;
        d.edge = edge;
        d.mesh = draw;
        out.push_back(std::move(d));
    }

    CubeDraw rectangle(CubeSend send, const Rect& record, const char* name, TargetName target, TargetName source, BlendOp blend) const {
        CubeDraw d;
        d.send = send;
        d.rectangle = RectDraw{record, name, target, withState(fromTarget(source, false, input.width, input.height), blend, DepthTest::Always)};
        return d;
    }

    // HDD module_clock_237350: eight sends and the half-buffer sprite.
    void cube() {
        const RodRecord& rod = c.record;
        if (rod.sy < 0) return;
        const auto [centreX, centreY] = MeshDraws::centre(rod, view, screen);
        const float cx = centreX * c.centreFactors[0], cy = centreY * c.centreFactors[0];
        const uint32_t all = MeshDraws::allFaces(rod.faces);
        const auto bent = [&](CubeSend send, bool nearSide) { push(send, false, meshes.refracted(MeshId::Cube, rod, nearSide, all, cx, cy, 0)); };
        const auto grain = [&](CubeSend send, bool nearSide, float ds, float dt) { push(send, false, meshes.textured(MeshId::Cube, rod, rod.textured, nearSide, all, false, ds, dt, 0.0f)); };
        bent(CubeSend::RefractedFar, false);
        grain(CubeSend::GrainOffsetFar, false, rod.pair[0], rod.pair[1]);
        grain(CubeSend::GrainPlainFar, false, 0.0f, 0.0f);
        push(CubeSend::EdgeColour, true, meshes.edgeTint(MeshId::Cube, rod, false));
        push(CubeSend::Depth, true, meshes.solid(MeshId::Cube, rod, {0, 0, 0, 0x20}, true, 1));
        const int32_t w = input.width, h = input.height;
        const int32_t sign = static_cast<int32_t>(static_cast<uint32_t>(w) >> 31);
        c.half.x1 = ((w + sign) >> 1) << 4;
        c.half.y1 = h << 4;
        c.half.u1 = ((w + sign) << 3) | 8;
        c.half.v1 = (h << 4) + 8;
        out.push_back(rectangle(CubeSend::HalfBuffer, c.half, "cube half", TargetName::Work, TargetName::RefractionSource, BlendOp::Add));
        bent(CubeSend::RefractedNear, true);
        grain(CubeSend::GrainOffsetNear, true, rod.pair[0], rod.pair[1]);
        grain(CubeSend::GrainPlainNear, true, 0.0f, 0.0f);
    }

    // HDD module_clock_237860: one cube in the highlight layer, two sends over the near faces. The shade has no edge
    // smoothing above 0x40.
    void layer() {
        const RodRecord& rod = c.record;
        if (rod.sy < 0) return;
        push(CubeSend::LayerReflection, true, meshes.reflected(MeshId::Cube, rod, rod.reflection, true, MeshDraws::allFaces(rod.faces)));
        push(CubeSend::LayerAlpha, !(rod.reflection[3] > 0x40), meshes.solid(MeshId::Cube, rod, {0, 0, 0, rod.reflection[3]}, true, 0));
    }
};

}

// The ramp's tick, one step of the list, then the pass.
std::vector<CubeDraw> Cubes::frame(CubeState& c, HeadState& head, const ClockState& clock, const CubeFrameInputs& in) {
    std::vector<CubeDraw> out;
    out.reserve(kExpectedDraws);
    tickRamp(c.ramp);
    ringStep(c);

    const float scale = static_cast<float>(c.ramp.counter) / static_cast<float>(in.body);
    if (c.ramp.state == 0) return out;

    CubePass pass{c, c.view, c.screen, in, MeshDraws{c.view, c.screen, in.width, in.height, in.field}, out};
    const int32_t w = in.width, h = in.height;
    const int32_t position = c.list.position;
    const int32_t whole = position / kStep, part = position % kStep;
    const int32_t spin = clock.spin.value_or(0);

    const int32_t weight = (part << 7) / kStep;
    for (int32_t slot = 0; slot < 6; ++slot) {
        c.record.base = slot == 2 ? mix(c.colours.selected, c.colours.plain, 128 - weight) : slot == 3 ? mix(c.colours.selected, c.colours.plain, weight) : c.colours.plain;
        place(c, wrap(whole + slot - 2, 60), c.list.position, scale, spin);
        pass.cube();
    }
    CubeDraw clear;
    clear.send = CubeSend::LayerClear;
    clear.clear = c.layerClear;
    out.push_back(std::move(clear));
    for (int32_t slot = 0; slot < 6; ++slot) {
        const int32_t fade = ((std::abs(-2 * kStep + slot * kStep - part) - 2 * kStep) << 7) / kStep;
        if (!(fade < 128)) continue;
        c.record.reflection[3] = 128 - (fade > -1 ? fade : 0);
        place(c, wrap(whole + slot - 2, 60), position, scale, spin);
        pass.layer();
    }

    c.added.x1 = w << 4;
    c.added.y1 = h << 4;
    c.added.u1 = (w << 4) + 8;
    c.added.v1 = (h << 4) + 8;
    out.push_back(pass.rectangle(CubeSend::Added, c.added, "cubes added", TargetName::RefractionSource, TargetName::Work, BlendOp::Add));
    const uint32_t level = static_cast<uint32_t>(clock.level);
    const uint32_t trips = level < 5 ? 5 - level : 0;
    for (uint32_t k = 0; k < trips; ++k) {
        const int32_t x = blurShrinkX(w) - 0x20 * static_cast<int32_t>(k);
        c.chain.x1 = x;
        c.chain.y1 = 0x954 - 0x10 * static_cast<int32_t>(k);
        c.chain.u1 = (w << 4) + 8;
        c.chain.v1 = ((h - 1) << 4) + 8;
        out.push_back(pass.rectangle(CubeSend::ChainShrink, c.chain, "cubes chain shrink", TargetName::Work, TargetName::RefractionSource, BlendOp::AlphaOver));
        c.chain.x1 = w << 4;
        c.chain.y1 = (h - 1) << 4;
        c.chain.u1 = x + 8;
        c.chain.v1 = 0x95c - 0x10 * static_cast<int32_t>(k);
        out.push_back(pass.rectangle(CubeSend::ChainStretch, c.chain, "cubes chain stretch", TargetName::RefractionSource, TargetName::Work, BlendOp::AlphaOver));
    }
    head.copy.x1 = w << 4;
    head.copy.y1 = h << 4;
    head.copy.u1 = (w << 4) + 8;
    head.copy.v1 = (h << 4) + 8;
    head.copy.blend = 1;
    out.push_back(pass.rectangle(CubeSend::ToDisplay, head.copy, "cubes to display", TargetName::Display, TargetName::RefractionSource, BlendOp::AlphaOver));
    return out;
}

void Cubes::draw(DrawList& out, CubeState& cubes, HeadState& head, const ClockState& clock, const CubeFrameInputs& in) {
    emitCubes(out, frame(cubes, head, clock, in), in.width, in.height);
}

}
