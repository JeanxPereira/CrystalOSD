#include "Scene/Browser/IconRender.hpp"

namespace scene::browser {

namespace {

constexpr float kGsOrigin = 2048.0f;

}

// HDD OSD 0x002567D0 and the GS state its draw leaves (A+D writes of the draw, measured on the capture at the first kick):
// TEX0 128 x 128 PSMCT16 at 0x3A98, TCC 0, MODULATE; TEX1 linear; CLAMP 5; ALPHA (Cs - Cd) * As + Cd; TEST ZTE, ZGEQUAL;
// the vertices as the packet's PRIM names them.
template <class A>
bool IconRenderer<A>::draw(Frame& frame, int32_t slot, const IconDrawCall& call) {
    const IconKick kick = IconDraw<A>::draw(m_slots, slot, call.world, call.vp, call.counter, call.stamp, call.lights);
    if (!kick.kicked) return false;
    const IconSlotData& data = m_slots.slot(slot).data;
    m_vu.beginDraw(static_cast<int32_t>(data.shapes), kick.vu);
    const float offsetX = kGsOrigin - static_cast<float>(frame.width) / 2.0f;
    const float offsetY = kGsOrigin - static_cast<float>(frame.height) / 2.0f;
    for (const std::vector<IconQuad>& chunk : data.chunks) {
        const IconTriangles triangles = iconTriangles(m_vu.runChunk(chunk), m_gs, offsetX, offsetY);
        if (triangles.vertices.empty()) continue;
        Material m;
        if (triangles.textured && data.textured) {
            m.source = SourceKind::Texture;
            m.texture = kIconTextureBase + slot;
        }
        m.coordinates = CoordinateKind::Projective;
        m.sampling = Sampling::Clamp;
        m.bilinear = true;
        m.blend = BlendOp::AlphaOver;
        m.depthTest = DepthTest::GreaterEqual;
        m.depthWrite = true;
        m.gouraud = triangles.gouraud;
        Pass* last = frame.passes.empty() ? nullptr : &frame.passes.back();
        if (!last || last->name != "browser icon" || !(last->material == m) || last->edgeSmoothing != triangles.antialias || last->primBlend != triangles.blend) {
            Pass pass;
            pass.name = "browser icon";
            pass.topology = PassTopology::Triangles;
            pass.material = m;
            pass.halfLine = true;
            pass.edgeSmoothing = triangles.antialias;
            pass.primBlend = triangles.blend;
            frame.passes.push_back(std::move(pass));
            last = &frame.passes.back();
        }
        last->vertices.insert(last->vertices.end(), triangles.vertices.begin(), triangles.vertices.end());
    }
    return true;
}

#ifndef SCENE_NATIVE_ONLY
template class IconRenderer<EeArithmetic>;
#endif
template class IconRenderer<NativeArithmetic>;

}
