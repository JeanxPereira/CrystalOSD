#include "Scene/Browser/IconRender.hpp"

#include "Scene/Browser/IconVertices.hpp"

namespace scene::browser {

namespace {

constexpr float kGsOrigin = 2048.0f;

}

// HDD OSD 0x002567D0 and the GS state its draw leaves (A+D writes of the draw, measured on the capture at the first kick):
// TEX0 128 x 128 PSMCT16 at 0x3A98, TCC 0, MODULATE; TEX1 linear; CLAMP 5; ALPHA (Cs - Cd) * As + Cd; TEST ZTE, ZGEQUAL;
// the vertices as the packet's PRIM names them.
bool IconRenderer::draw(Frame& frame, int32_t slot, const IconDrawCall& call) {
    const IconKick kick = IconDraw::draw(m_slots, slot, call.world, call.vp, call.counter, call.stamp, call.lights);
    if (!kick.kicked) return false;
    const IconSlots::Slot& slotState = m_slots.slot(slot);
    const IconSlotData& data = slotState.data;
    IconShade shade;
    shade.clip = iconClip(call.vp, call.world);
    shade.normal = call.lights.normal;
    shade.colour = call.lights.colour;
    shade.weights = std::span<const float>(slotState.weights.data(), 8);
    shade.cullBias = slotState.weights[kIconHeaderWeight];
    const float offsetX = kGsOrigin - static_cast<float>(frame.width) / 2.0f;
    const float offsetY = kGsOrigin - static_cast<float>(frame.height) / 2.0f;
    std::vector<Vertex> vertices;
    iconVertices(data.mesh, shade, offsetX, offsetY, vertices);
    if (vertices.empty()) return true;
    Material m;
    if ((data.mesh.flags & kIconFlagTexture) != 0 && data.textured) {
        m.source = SourceKind::Texture;
        m.texture = kIconTextureBase + slot;
    }
    m.coordinates = CoordinateKind::Projective;
    m.sampling = Sampling::Clamp;
    m.bilinear = true;
    m.blend = BlendOp::AlphaOver;
    m.depthTest = DepthTest::GreaterEqual;
    m.depthWrite = true;
    m.gouraud = (data.mesh.flags & kIconFlagIip) != 0;
    Pass* last = frame.passes.empty() ? nullptr : &frame.passes.back();
    if (!last || last->name != "browser icon" || !(last->material == m) || !last->edgeSmoothing) {
        Pass pass;
        pass.name = "browser icon";
        pass.topology = PassTopology::Triangles;
        pass.material = m;
        pass.edgeSmoothing = true;
        frame.passes.push_back(std::move(pass));
        last = &frame.passes.back();
    }
    last->vertices.insert(last->vertices.end(), vertices.begin(), vertices.end());
    return true;
}


}
