#include "Scene/Clock/MeshDraws.hpp"

#include <stdexcept>

namespace scene {

namespace {

void put(std::array<float, 16>& out, const Mat4& m) {
    for (size_t r = 0; r < 4; ++r)
        for (size_t c = 0; c < 4; ++c) out[r * 4 + c] = m[r][c];
}

void colourOf(MeshDraw& draw, const Colour& colour) {
    draw.r = colour[0];
    draw.g = colour[1];
    draw.b = colour[2];
    draw.a = colour[3];
}

}

uint32_t MeshDraws::allFaces(int32_t count) {
    if (count < 0 || count > 32) throw std::runtime_error("a mesh with " + std::to_string(count) + " faces does not fit a face mask");
    return count == 32 ? 0xffffffffu : (1u << count) - 1;
}

std::pair<float, float> MeshDraws::centre(const RodRecord& rod, const Mat4& view, const Mat4& screen) {
    using M = Matrix;
    const Mat4 m = M::multiply(view, rod.local);
    Vec4 on = M::apply(screen, M::apply(m, {0, 0, 0, 1}));
    const float inverse = 1.0f / on[3];
    for (float& x : on) x = x * inverse;
    return {on[0] - 2048.0f, on[1] - 2048.0f};
}

MeshDraw MeshDraws::base(MeshId mesh, MeshEmitter emitter, const RodRecord& rod, bool nearSide, uint32_t mask) const {
    MeshDraw draw;
    put(draw.modelView, Matrix::multiply(m_view, rod.local));
    put(draw.screen, m_screen);
    draw.sx = rod.sx;
    draw.sy = rod.sy;
    draw.sz = rod.sz;
    draw.faces = rod.faces;
    draw.mask = static_cast<int32_t>(mask & allFaces(rod.faces));
    draw.nearSide = nearSide ? 1 : 0;
    draw.emitter = static_cast<int32_t>(emitter);
    draw.width = m_width;
    draw.height = m_height;
    draw.field = m_field;
    draw.number = rod.number;
    draw.mesh = static_cast<int32_t>(mesh);
    return draw;
}

MeshDraw MeshDraws::refracted(MeshId mesh, const RodRecord& rod, bool nearSide, uint32_t mask, float cx, float cy, int32_t extra) const {
    MeshDraw draw = base(mesh, MeshEmitter::Refracted, rod, nearSide, mask);
    draw.strength = rod.strength;
    draw.refraction = rod.refraction;
    draw.cx = cx;
    draw.cy = cy;
    draw.extra = extra;
    colourOf(draw, rod.base);
    return draw;
}

MeshDraw MeshDraws::textured(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, uint32_t mask, bool stepped, float ds, float dt, float lift) const {
    MeshDraw draw = base(mesh, MeshEmitter::Textured, rod, nearSide, mask);
    draw.stepped = stepped ? 1 : 0;
    draw.ds = ds;
    draw.dt = dt;
    draw.lift = lift;
    colourOf(draw, colour);
    return draw;
}

MeshDraw MeshDraws::reflected(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, uint32_t mask) const {
    MeshDraw draw = base(mesh, MeshEmitter::Reflected, rod, nearSide, mask);
    colourOf(draw, colour);
    return draw;
}

MeshDraw MeshDraws::edgeTint(MeshId mesh, const RodRecord& rod, bool nearSide) const {
    MeshDraw draw = base(mesh, MeshEmitter::EdgeTint, rod, nearSide, allFaces(rod.faces));
    colourOf(draw, rod.base);
    return draw;
}

MeshDraw MeshDraws::solid(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, int32_t depthStep) const {
    MeshDraw draw = base(mesh, MeshEmitter::Solid, rod, nearSide, allFaces(rod.faces));
    draw.depthStep = depthStep;
    colourOf(draw, colour);
    return draw;
}

}
