#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "Scene/DrawList.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene {

struct ClockState;
struct ClockConstants;

// The rod's mesh: each face a triangle strip of four vertices.
struct RodMesh {
    std::vector<Vec4> positions;
    std::vector<Vec4> normals;
    std::vector<Vec4> coordinates;
};
RodMesh loadRodMesh(const std::filesystem::path& file);

// The rod record.
struct RodRecord {
    int32_t number = 0;
    int32_t faces = 0;
    Mat4 local{};
    float sx = 0, sy = 0, sz = 0;
    Colour base{};
    float strength = 0;
    Colour textured{};
    std::array<float, 2> pair{};
    float refraction = 0;
    Colour reflection{};
    Colour extra{};
};

// The five sends of a rod and the two of an extra pass.
enum class RodSendKind { RefractedFar, GrainSubtracted, GrainAdded, RefractedNearToFrame, RefractedNearToRefraction, Reflection, Grain };

Material rodMaterial(RodSendKind kind, bool split, int32_t grainTexture, int32_t width, int32_t height);

// The draw list: deepest first; a new node goes in
// front of the first one that is not deeper than it.
struct DepthNode {
    bool orb = false;
    int32_t index = 0;
    float key = 0;
};
inline void insertByDepth(std::vector<DepthNode>& list, const DepthNode& node) {
    size_t at = 0;
    while (at < list.size() && node.key < list[at].key) ++at;
    list.insert(list.begin() + static_cast<std::ptrdiff_t>(at), node);
}

// The rods of a frame. The rod
// template is state: it is written in place each frame and carried to the next.
class Rods {
public:
    explicit Rods(const RodRecord& rodTemplate);

    std::vector<DepthNode> place(const ClockState& clock, const Mat4& view);
    void draw(DrawList& out, const ClockState& clock, const ClockConstants& k, int32_t index, const Mat4& view, const Mat4& screen);
    void drawExtra(DrawList& out, const ClockState& clock, const ClockConstants& k, int32_t pass, const Mat4& view, const Mat4& screen);

    const RodRecord& rodTemplate() const { return m_template; }
    RodRecord& rodTemplate() { return m_template; }

    static Mat4 rodMatrix(int32_t i, int32_t ring, int32_t spin);
    static float depthKey(const Mat4& view, const Mat4& local) { return Matrix::apply(view, local[3])[2]; }

private:
    struct Placed {
        RodRecord record;
        float t = -1;
        bool split = false;
        float cx = 0, cy = 0;
        RodRecord a, b;
    };

    RodRecord m_template;
    std::vector<DepthNode> m_list;
    std::array<Placed, 12> m_placed;
};

}
