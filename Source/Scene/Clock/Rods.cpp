#include "Scene/Clock/Rods.hpp"

#include <array>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "Scene/Clock/ClockConstants.hpp"
#include "Scene/Clock/RodEmitters.hpp"

namespace scene {

namespace {

std::vector<Vec4> vectors(const nlohmann::json& part) {
    const nlohmann::json& bits = part.at("bits");
    if (bits.size() % 4 != 0) throw std::runtime_error("rod mesh: a part is not whole vectors");
    std::vector<Vec4> out(bits.size() / 4);
    for (size_t i = 0; i < bits.size(); ++i) out[i / 4][i % 4] = asFloat(static_cast<uint32_t>(std::stoul(bits.at(i).get<std::string>(), nullptr, 16)));
    return out;
}

constexpr float kRodsShownAbove = 0.05f;

struct Set {
    RodRecord rod;
    std::vector<const RodFace*> faces;
    float lift;
};

using Sided = std::vector<std::pair<const Set*, const RodFace*>>;

struct SetList {
    std::array<Set, 2> items;
    size_t count = 0;
    const Set* begin() const { return items.data(); }
    const Set* end() const { return items.data() + count; }
};

void sideOf(Sided& faces, const SetList& sets, bool side) {
    faces.clear();
    for (const Set& set : sets)
        for (const RodFace* face : set.faces)
            if ((face->flag != 0) == side) faces.push_back({&set, face});
}

void reset(Set& set, const RodRecord& rod, float lift) {
    set.rod = rod;
    set.faces.clear();
    set.lift = lift;
}

// The pieces drawn: the whole rod, or piece A's faces 8 and up and piece B's all but 8 and 9.
void setsOf(SetList& sets, bool split, const RodTransform& whole, const RodTransform& pieceA, const RodTransform& pieceB, const RodRecord& a, const RodRecord& b, float lift) {
    if (!split) {
        Set& only = sets.items[0];
        reset(only, a, 0.0f);
        for (const RodFace& face : whole.faces) only.faces.push_back(&face);
        sets.count = 1;
        return;
    }
    Set& first = sets.items[0];
    reset(first, a, 0.0f);
    for (const RodFace& face : pieceA.faces)
        if (face.index >= 8) first.faces.push_back(&face);
    Set& second = sets.items[1];
    reset(second, b, lift);
    for (const RodFace& face : pieceB.faces)
        if (face.index != 8 && face.index != 9) second.faces.push_back(&face);
    sets.count = 2;
}

// Piece B's texture offsets move by 2 t s.
float liftOf(float t, float sy) { return t * sy + t * sy; }

std::string label(bool names, const std::string& name, const char* suffix) { return names ? name + suffix : std::string(); }

const char* suffixOf(RodSendKind kind) {
    switch (kind) {
    case RodSendKind::RefractedFar: return " refracted far";
    case RodSendKind::GrainSubtracted: return " grain subtracted";
    case RodSendKind::GrainAdded: return " grain added";
    case RodSendKind::RefractedNearToFrame: return " refracted near to the frame";
    case RodSendKind::RefractedNearToRefraction: return " refracted near to the refraction buffer";
    case RodSendKind::Reflection: return " reflection";
    case RodSendKind::Grain: return " grain";
    }
    throw std::runtime_error("unknown rod send");
}

TargetName targetOf(RodSendKind kind) {
    switch (kind) {
    case RodSendKind::RefractedNearToFrame: return TargetName::Display;
    case RodSendKind::RefractedNearToRefraction: return TargetName::RefractionSource;
    default: return TargetName::Work;
    }
}

void emitFace(DrawList& out, const std::string& name, RodSendKind kind, const RodFaceDraw& face, bool split, int32_t grainTexture, int32_t width, int32_t height) {
    out.state({label(out.names(), name, suffixOf(kind)), targetOf(kind), PassTopology::Triangles, rodMaterial(kind, face.edgeSmoothing, split, grainTexture, width, height), face.edgeSmoothing, true});
    out.strip(face.strip);
}

}

// The state of each send. The refracted
// faces have no blending; AA1 blends their edges with the ALPHA register as it stands.
Material rodMaterial(RodSendKind kind, bool edge, bool split, int32_t grainTexture, int32_t width, int32_t height) {
    const BlendOp bent = edge ? BlendOp::AlphaOver : BlendOp::Opaque;
    switch (kind) {
    case RodSendKind::RefractedFar:
        return withState(fromTarget(TargetName::RefractionSource, false, width, height), bent, DepthTest::Always);
    case RodSendKind::GrainSubtracted:
        return withState(fromTexture(2, CoordinateKind::Projective, Sampling::Repeat), BlendOp::Subtract, DepthTest::GreaterEqual);
    case RodSendKind::GrainAdded:
        return withState(fromTexture(2, CoordinateKind::Projective, Sampling::Repeat), BlendOp::Add, DepthTest::GreaterEqual);
    case RodSendKind::RefractedNearToFrame:
    case RodSendKind::RefractedNearToRefraction:
        return withState(fromTarget(TargetName::Work, false, width, height), bent, DepthTest::GreaterEqual);
    case RodSendKind::Reflection:
        return withState(fromTexture(0, CoordinateKind::Texel, Sampling::Clamp), BlendOp::Opaque, split ? DepthTest::GreaterEqual : DepthTest::Always);
    case RodSendKind::Grain:
        return withState(fromTexture(grainTexture, CoordinateKind::Projective, Sampling::Repeat), BlendOp::Subtract, DepthTest::Always);
    }
    throw std::runtime_error("unknown rod send");
}

RodMesh loadRodMesh(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + file.string());
    const nlohmann::json j = nlohmann::json::parse(in);
    RodMesh mesh{vectors(j.at("positions")), vectors(j.at("normals")), vectors(j.at("coordinates"))};
    const size_t faces = j.at("faces").get<size_t>();
    if (mesh.normals.size() < faces || mesh.positions.size() < faces * 4 || mesh.coordinates.size() < faces * 4)
        throw std::runtime_error("rod mesh: fewer vectors than faces");
    return mesh;
}

Rods::Rods(RodMesh mesh, const RodRecord& rodTemplate) : m_mesh(std::move(mesh)), m_template(rodTemplate) {}

// The rod's matrix chain.
Mat4 Rods::rodMatrix(int32_t i, int32_t ring, int32_t spin) {
    using M = Matrix;
    Mat4 m = M::rotateY(M::rotateZ(M::identity(), ring), spin);
    m = M::rotateZ(m, s16(((i << 16) / 12) - 0x8000));
    m = M::move(m, 0.0f, 20.0f, 0.0f);
    return M::rotateY(m, s16(s16(spin) << 2));
}

// "Transform".
RodTransform Rods::transform(const RodRecord& rod, const Mat4& view, const Mat4& screen, const RodMesh& mesh) {
    using M = Matrix;
    const Mat4 m = M::multiply(view, rod.local);
    Vec4 centre = M::apply(screen, M::apply(m, {0, 0, 0, 1}));
    const float inverse = 1.0f / centre[3];
    for (float& x : centre) x = x * inverse;
    RodTransform out{centre[0] - 2048.0f, centre[1] - 2048.0f, centre[2], {}};
    out.faces.reserve(static_cast<size_t>(rod.faces));
    for (int32_t i = 0; i < rod.faces; ++i) {
        RodFace face;
        face.index = i;
        face.normal = M::apply(m, mesh.normals.at(static_cast<size_t>(i)));
        for (size_t k = 0; k < 4; ++k) {
            const size_t at = static_cast<size_t>(i) * 4 + k;
            const Vec4& p = mesh.positions.at(at);
            RodFaceVertex& v = face.vertices[k];
            v.eye = M::apply(m, {p[0] * rod.sx, p[1] * rod.sy, p[2] * rod.sz, 1.0f});
            Vec4 on = M::apply(screen, v.eye);
            v.q = 1.0f / on[3];
            for (float& x : on) x = x * v.q;
            v.screen = on;
            const Vec4& st = mesh.coordinates.at(at);
            v.s = st[0];
            v.t = st[1] * rod.sy;
            for (size_t n = 0; n < 3; ++n) v.fixed[n] = toInt(on[n] * 16.0f);
        }
        const Vec4& v0 = face.vertices[0].screen;
        const float e2x = face.vertices[2].screen[0] - v0[0], e2y = face.vertices[2].screen[1] - v0[1];
        const float e1x = face.vertices[1].screen[0] - v0[0], e1y = face.vertices[1].screen[1] - v0[1];
        face.flag = e2x * e1y - e2y * e1x > 0 ? 0 : 1;
        out.faces.push_back(face);
    }
    return out;
}

// 1 - |eye direction. normal| at the face's first vertex.
float Rods::edgeTerm(const RodFace& face) {
    using M = Matrix;
    const Vec4& eye = face.vertices[0].eye;
    const float d = M::dot(M::normalize({eye[0], eye[1], eye[2]}), {face.normal[0], face.normal[1], face.normal[2]});
    return 1.0f - (d < 0 ? -d : d);
}

// The rods' part: each rod's record and its place in the depth list.
std::vector<DepthNode> Rods::place(const ClockState& clock, const Mat4& view) {
    m_list.clear();
    if (!(kRodsShownAbove < clock.state.rods[0].appearance)) return m_list;
    m_list.reserve(12);

    for (int32_t i = 0; i < 12; ++i) {
        const uint32_t number = (static_cast<uint32_t>(i) + static_cast<uint32_t>(clock.state.currentRod)) % 12u;
        const RodState& light = clock.state.rods[number];
        m_template.local = rodMatrix(i, clock.state.rodAngle, clock.state.secondsAngle);
        m_template.number = static_cast<int32_t>(number);
        m_template.sy = light.appearance;
        m_template.base = light.base;
        m_template.reflection = light.reflection;
        m_template.strength = i == 0 ? 200.0f : 160.0f;
        Placed& rod = m_placed[static_cast<size_t>(i)];
        rod = {};
        rod.record = m_template;
        rod.t = i == 0 ? light.progress : -1.0f;
        insertByDepth(m_list, {false, i, depthKey(view, rod.record.local)});
    }
    return m_list;
}

// One rod's five sends.
void Rods::draw(DrawList& out, const ClockState& clock, const ClockConstants& k, int32_t index, const Mat4& view, const Mat4& screen) {
    using E = RodEmitters;
    Placed& rod = m_placed[static_cast<size_t>(index)];
    if (rod.record.sy < 0) return;
    const E emit{k.width, k.height, clock.scene.field};
    rod.whole = transform(rod.record, view, screen, m_mesh);
    rod.cx = rod.whole.cx * E::kNineTenths;
    rod.cy = rod.whole.cy * E::kNineTenths;
    if (rod.t > 0) {
        const float s = rod.record.sy;
        RodRecord a = rod.record, b = rod.record;
        a.sy = rod.t * s;
        a.strength = index == 0 ? 100.0f : 0.0f;
        a.base = clock.state.accent;
        b.sy = (1.0f - rod.t) * s;
        b.local[3] = Matrix::apply(rod.record.local, {0.0f, s * 26.0f * rod.t, 0.0f, 1.0f});
        rod.split = true;
        rod.a = a;
        rod.b = b;
        rod.pieceA = transform(a, view, screen, m_mesh);
        rod.pieceB = transform(b, view, screen, m_mesh);
    }
    SetList sets;
    Sided side;
    if (rod.split) setsOf(sets, true, rod.whole, rod.pieceA, rod.pieceB, rod.a, rod.b, liftOf(rod.t, rod.record.sy));
    else setsOf(sets, false, rod.whole, rod.pieceA, rod.pieceB, rod.record, rod.record, 0.0f);
    const std::string name = out.names() ? "rod " + std::to_string(rod.record.number) : std::string();
    const auto bent = [&](RodSendKind kind, bool nearSide, int32_t extra) {
        sideOf(side, sets, nearSide);
        for (const auto& [set, face] : side) emitFace(out, name, kind, emit.refracted(*face, set->rod, rod.cx, rod.cy, extra), rod.split, 2, k.width, k.height);
    };
    const auto grain = [&](RodSendKind kind, bool paired) {
        sideOf(side, sets, false);
        for (const auto& [set, face] : side) {
            const auto [ds, dt] = E::offsets(set->rod, *face, set->lift, paired);
            emitFace(out, name, kind, emit.textured(*face, set->rod.textured, ds, dt), rod.split, 2, k.width, k.height);
        }
    };
    bent(RodSendKind::RefractedFar, false, 0);
    grain(RodSendKind::GrainSubtracted, false);
    grain(RodSendKind::GrainAdded, true);
    bent(RodSendKind::RefractedNearToFrame, true, 0);
    bent(RodSendKind::RefractedNearToRefraction, true, 0xff);
}

// Two passes over the list. A split rod's pieces take the
// fourth colour as their reflection; a whole rod keeps its own.
void Rods::drawExtra(DrawList& out, const ClockState& clock, const ClockConstants& k, int32_t pass) {
    using E = RodEmitters;
    const E emit{k.width, k.height, clock.scene.field};
    const std::string name = out.names() ? "extra pass " + std::to_string(pass) : std::string();
    out.clear(label(out.names(), name, " clear"), TargetName::Work, {0, 0, 0, 0x80}, k.width, k.height);
    SetList sets;
    Sided side;
    for (const DepthNode& node : m_list) {
        const Placed& rod = m_placed[static_cast<size_t>(node.index)];
        if (rod.record.sy < 0) continue;
        if (rod.split) {
            RodRecord a = rod.a, b = rod.b;
            a.strength = rod.record.strength;
            a.base = rod.record.base;
            a.reflection = clock.state.fourth;
            b.reflection = clock.state.fourth;
            setsOf(sets, true, rod.whole, rod.pieceA, rod.pieceB, a, b, liftOf(rod.t, rod.record.sy));
        } else {
            setsOf(sets, false, rod.whole, rod.pieceA, rod.pieceB, rod.record, rod.record, 0.0f);
        }
        const int32_t grainTexture = (pass != 0) == rod.split ? 3 : 2;
        const std::string rodName = out.names() ? name + " rod " + std::to_string(rod.record.number) : std::string();
        sideOf(side, sets, true);
        for (const auto& [set, face] : side) emitFace(out, rodName, RodSendKind::Reflection, emit.reflected(*face, set->rod.reflection), rod.split, grainTexture, k.width, k.height);
        for (const auto& [set, face] : side) {
            const auto [ds, dt] = E::offsets(set->rod, *face, set->lift, pass != 0);
            emitFace(out, rodName, RodSendKind::Grain, emit.textured(*face, set->rod.extra, ds, dt), rod.split, grainTexture, k.width, k.height);
        }
    }
    out.state({label(out.names(), name, " added to the frame"), TargetName::Display, PassTopology::Sprites,
             withState(fromTarget(TargetName::Work, false, k.width, k.height), BlendOp::Add, DepthTest::Always), false, false});
    const float w = static_cast<float>(k.width), h = static_cast<float>(k.height);
    out.sprite({0, 0, 0, 0.5f, 0.5f, 1, 0x80, 0x80, 0x80, 30}, {w, h, 0, w + 0.5f, h + 0.5f, 1, 0x80, 0x80, 0x80, 30});
}

}
