#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Frame.hpp"

namespace scene {

using Colour = std::array<int32_t, 4>;

struct DrawState {
    std::string name;
    TargetName target = TargetName::Display;
    PassTopology topology = PassTopology::Triangles;
    Material material;
    bool edgeSmoothing = false;
    bool halfLine = false;
    bool primBlend = false;
};

class DrawList {
public:
    explicit DrawList(Frame& frame, bool names) : m_frame(frame), m_names(names) {}
    bool names() const { return m_names; }
    void state(DrawState state) { m_state = std::move(state); }
    void cut() { m_cut = true; }

    std::vector<Vertex>& scratch();
    std::vector<Vertex>& held() { return m_held; }

    void strip(std::span<const Vertex> vertices);
    void lineStrip(std::span<const Vertex> vertices);
    void fan(std::span<const Vertex> vertices);
    void sprite(Vertex first, const Vertex& second);
    void clear(std::string name, TargetName target, const Colour& colour, int32_t width, int32_t height);

private:
    template <size_t N>
    void put(std::array<Vertex, N> primitive);

    Frame& m_frame;
    bool m_names;
    DrawState m_state;
    bool m_cut = false;
    std::vector<Vertex> m_scratch;
    std::vector<Vertex> m_held;
};

Material fromTarget(TargetName target, bool colourOnly, int32_t width, int32_t height);
Material fromTexture(int32_t texture, CoordinateKind coordinates, Sampling sampling);
Material withState(Material material, BlendOp blend, DepthTest depth);

}
