#include "Scene/Interpolate.hpp"

#include <cmath>
#include <cstdint>
#include <utility>

namespace scene {

namespace {

// Further than this in one logic frame is a cut, not motion: pixels of the 640-wide layout, and for projective
// coordinates the part of the texture.
constexpr float kLargestStep = 48.0f;
constexpr float kLargestProjectiveStep = 0.25f;

float mix(float a, float b, float t) { return a + (b - a) * t; }

uint8_t mixByte(uint8_t a, uint8_t b, float t) { return static_cast<uint8_t>(std::lround(mix(float(a), float(b), t))); }

int32_t mixInt(int32_t a, int32_t b, float t) { return static_cast<int32_t>(std::lround(mix(float(a), float(b), t))); }

bool jumps(const Pass& a, const Pass& b) {
    const bool projective = b.material.coordinates == CoordinateKind::Projective;
    for (size_t i = 0; i < b.vertices.size(); ++i) {
        const Vertex& p = a.vertices[i];
        const Vertex& q = b.vertices[i];
        if (std::fabs(q.x - p.x) > kLargestStep || std::fabs(q.y - p.y) > kLargestStep) return true;
        if (b.material.source == SourceKind::None) continue;
        const float du = projective ? q.u / q.q - p.u / p.q : q.u - p.u, dv = projective ? q.v / q.q - p.v / p.q : q.v - p.v;
        const float largest = projective ? kLargestProjectiveStep : kLargestStep;
        if (!(std::fabs(du) <= largest && std::fabs(dv) <= largest)) return true;
    }
    return false;
}

void mixMesh(const MeshDraw& a, MeshDraw& b, float t) {
    for (size_t i = 0; i < b.modelView.size(); ++i) b.modelView[i] = mix(a.modelView[i], b.modelView[i], t);
    for (size_t i = 0; i < b.screen.size(); ++i) b.screen[i] = mix(a.screen[i], b.screen[i], t);
    for (auto [from, to] : {std::pair{&a.sx, &b.sx}, {&a.sy, &b.sy}, {&a.sz, &b.sz}, {&a.strength, &b.strength}, {&a.refraction, &b.refraction}, {&a.cx, &b.cx},
                            {&a.cy, &b.cy}, {&a.ds, &b.ds}, {&a.dt, &b.dt}, {&a.lift, &b.lift}})
        *to = mix(*from, *to, t);
    b.r = mixInt(a.r, b.r, t);
    b.g = mixInt(a.g, b.g, t);
    b.b = mixInt(a.b, b.b, t);
    b.a = mixInt(a.a, b.a, t);
}

bool sameMesh(const MeshDraw& a, const MeshDraw& b) {
    return a.mesh == b.mesh && a.faces == b.faces && a.mask == b.mask && a.emitter == b.emitter && a.number == b.number && a.nearSide == b.nearSide;
}

}

Frame interpolate(const Frame& from, const Frame& to, float t) {
    Frame out = to;
    if (t >= 1.0f || from.width != to.width || from.height != to.height || from.left != to.left || from.textureSet != to.textureSet || from.passes.size() != to.passes.size()) return out;
    for (size_t n = 0; n < out.passes.size(); ++n) {
        const Pass& a = from.passes[n];
        Pass& b = out.passes[n];
        if (a.target != b.target || a.topology != b.topology || !(a.material == b.material) || a.vertices.size() != b.vertices.size() || a.mesh.has_value() != b.mesh.has_value()) continue;
        if (b.mesh) {
            if (sameMesh(*a.mesh, *b.mesh)) mixMesh(*a.mesh, *b.mesh, t);
            continue;
        }
        if (jumps(a, b)) continue;
        for (size_t i = 0; i < b.vertices.size(); ++i) {
            const Vertex& p = a.vertices[i];
            Vertex& q = b.vertices[i];
            q.x = mix(p.x, q.x, t);
            q.y = mix(p.y, q.y, t);
            q.z = static_cast<uint32_t>(std::llround(mix(double(p.z), double(q.z), t)));
            q.u = mix(p.u, q.u, t);
            q.v = mix(p.v, q.v, t);
            q.q = mix(p.q, q.q, t);
            q.r = mixByte(p.r, q.r, t);
            q.g = mixByte(p.g, q.g, t);
            q.b = mixByte(p.b, q.b, t);
            q.a = mixByte(p.a, q.a, t);
        }
    }
    return out;
}

}
