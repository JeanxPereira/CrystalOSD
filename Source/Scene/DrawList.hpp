#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Frame.hpp"

namespace scene {

using Colour = std::array<int32_t, 4>;

inline uint8_t byteOf(float value, float scale) { return static_cast<uint8_t>(std::lround(value * scale)); }
inline uint32_t depthOf(float z) { return static_cast<uint32_t>(static_cast<int64_t>(z * 16.0f)) & 0xffffff; }

enum class Anchor { Frame, Centre, Left, Right };

inline Anchor edgeAnchor(int32_t x) { return x * 2 < kLayoutWidth ? Anchor::Left : Anchor::Right; }

struct DrawState {
    std::string name;
    TargetName target = TargetName::Display;
    PassTopology topology = PassTopology::Triangles;
    Material material;
    bool edgeSmoothing = false;
    std::optional<std::array<int32_t, 4>> scissor;
    Anchor anchor = Anchor::Frame;
};

class DrawList {
public:
    explicit DrawList(Frame& frame, bool names) : m_frame(frame), m_names(names) {}
    bool names() const { return m_names; }
    void state(DrawState state) { m_state = std::move(state); }
    void cut() { m_cut = true; }

    std::vector<Vertex>& scratch();

    void strip(std::span<const Vertex> vertices);
    void lineStrip(std::span<const Vertex> vertices);
    void fan(std::span<const Vertex> vertices);
    void sprite(Vertex first, const Vertex& second);
    void mesh(DrawState state, const MeshDraw& draw);
    void clear(std::string name, TargetName target, const Colour& colour, int32_t width, int32_t height);

private:
    template <size_t N>
    void put(std::array<Vertex, N> primitive);

    Frame& m_frame;
    bool m_names;
    DrawState m_state;
    bool m_cut = false;
    std::vector<Vertex> m_scratch;
};

Material fromTarget(TargetName target, bool colourOnly, int32_t width, int32_t height);
Material fromTexture(int32_t texture, CoordinateKind coordinates, Sampling sampling);
Material withState(Material material, BlendOp blend, DepthTest depth);

}
