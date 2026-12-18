#include "Scene/DrawList.hpp"

#include <stdexcept>
#include <utility>

namespace scene {

namespace {

Material sampled(SourceKind source, CoordinateKind coordinates, Sampling sampling) {
    Material m;
    m.source = source;
    m.coordinates = coordinates;
    m.sampling = sampling;
    m.bilinear = true;
    return m;
}

}

Material fromTarget(TargetName target, bool colourOnly, int32_t width, int32_t height) {
    Material m = sampled(SourceKind::Target, CoordinateKind::Texel, Sampling::ClampToRegion);
    m.sourceTarget = target;
    m.colourOnly = colourOnly;
    m.region = {0, width - 1, 0, height - 1};
    return m;
}

Material fromTexture(int32_t texture, CoordinateKind coordinates, Sampling sampling) {
    Material m = sampled(SourceKind::Texture, coordinates, sampling);
    m.texture = texture;
    return m;
}

Material withState(Material m, BlendOp blend, DepthTest depth) {
    m.blend = blend;
    m.depthTest = depth;
    return m;
}

std::vector<Vertex>& DrawList::scratch() {
    m_scratch.clear();
    return m_scratch;
}

void DrawList::strip(std::span<const Vertex> vertices) {
    for (size_t i = 0; i + 2 < vertices.size(); ++i) put(std::array<Vertex, 3>{vertices[i], vertices[i + 1], vertices[i + 2]});
}

void DrawList::lineStrip(std::span<const Vertex> vertices) {
    for (size_t i = 0; i + 1 < vertices.size(); ++i) put(std::array<Vertex, 2>{vertices[i], vertices[i + 1]});
}

void DrawList::fan(std::span<const Vertex> vertices) {
    for (size_t i = 1; i + 1 < vertices.size(); ++i) put(std::array<Vertex, 3>{vertices[0], vertices[i], vertices[i + 1]});
}

void DrawList::sprite(Vertex first, const Vertex& second) {
    first.z = second.z;
    put(std::array<Vertex, 2>{first, second});
}

void DrawList::mesh(DrawState state, const MeshDraw& draw) {
    m_frame.passes.push_back({std::move(state.name), state.target, state.topology, state.material, state.edgeSmoothing, {}, state.scissor, draw});
}

void DrawList::clear(std::string name, TargetName target, const Colour& colour, int32_t width, int32_t height) {
    state({std::move(name), target, PassTopology::Sprites, Material{}, false});
    const auto byte = [](int32_t c) { return static_cast<uint8_t>(c); };
    const Vertex first{0, 0, 0, 0, 0, 1, byte(colour[0]), byte(colour[1]), byte(colour[2]), byte(colour[3])};
    Vertex second = first;
    second.x = static_cast<float>(width);
    second.y = static_cast<float>(height);
    sprite(first, second);
}

template <size_t N>
void DrawList::put(std::array<Vertex, N> primitive) {
    if (!m_state.material.gouraud || m_state.topology == PassTopology::Sprites)
        for (Vertex& v : primitive) {
            v.r = primitive.back().r;
            v.g = primitive.back().g;
            v.b = primitive.back().b;
            v.a = primitive.back().a;
        }
    if (m_state.anchor != Anchor::Frame) {
        if (m_state.material.source == SourceKind::Target) throw std::logic_error("an anchored pass cannot sample a target");
        const float offset = m_state.anchor == Anchor::Centre ? float(m_frame.left) : m_state.anchor == Anchor::Right ? float(m_frame.width - kLayoutWidth) : 0.0f;
        for (Vertex& v : primitive) v.x += offset;
    }
    Pass* last = m_frame.passes.empty() ? nullptr : &m_frame.passes.back();
    if (!last || m_cut || last->mesh || last->target != m_state.target || last->topology != m_state.topology || !(last->material == m_state.material) ||
        last->edgeSmoothing != m_state.edgeSmoothing || last->scissor != m_state.scissor) {
        m_frame.passes.push_back({m_state.name, m_state.target, m_state.topology, m_state.material, m_state.edgeSmoothing, {}, m_state.scissor});
        last = &m_frame.passes.back();
        m_cut = false;
    }
    last->vertices.insert(last->vertices.end(), primitive.begin(), primitive.end());
}

}
