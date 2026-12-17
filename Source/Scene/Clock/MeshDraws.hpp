#pragma once
#include <cstdint>
#include <utility>

#include "Scene/Clock/Rods.hpp"
#include "Scene/DrawList.hpp"

namespace scene {

// The records of the rod and cube meshes the GPU draws: the model-view matrix, the screen matrix and what the
// emitter needs; the vertex shader transforms the faces and makes each emitter's coordinates and colour.
class MeshDraws {
public:
    static constexpr float kNineTenths = 0.9f;

    MeshDraws(const Mat4& view, const Mat4& screen, int32_t width, int32_t height, int32_t field) : m_view(view), m_screen(screen), m_width(width), m_height(height), m_field(field) {}

    static uint32_t allFaces(int32_t count);
    static std::pair<float, float> centre(const RodRecord& rod, const Mat4& view, const Mat4& screen);

    MeshDraw refracted(MeshId mesh, const RodRecord& rod, bool nearSide, uint32_t mask, float cx, float cy, int32_t extra) const;
    MeshDraw textured(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, uint32_t mask, bool stepped, float ds, float dt, float lift) const;
    MeshDraw reflected(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, uint32_t mask) const;
    MeshDraw edgeTint(MeshId mesh, const RodRecord& rod, bool nearSide) const;
    MeshDraw solid(MeshId mesh, const RodRecord& rod, const Colour& colour, bool nearSide, int32_t depthStep) const;

private:
    MeshDraw base(MeshId mesh, MeshEmitter emitter, const RodRecord& rod, bool nearSide, uint32_t mask) const;

    Mat4 m_view, m_screen;
    int32_t m_width, m_height, m_field;
};

}
