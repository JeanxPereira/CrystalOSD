#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "Scene/DrawList.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene {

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

// What the rods read of the clock's state.
struct RodLight {
    float appearance = 0;
    float progress = 0;
    Colour base{};
    Colour reflection{};
};
struct RodsInput {
    int32_t currentRod = 0;
    int32_t secondsAngle = 0;
    int32_t rodAngle = 0;
    std::array<RodLight, 12> rods{};
    Colour accent{};
    Colour fourth{};
    int32_t width = 640;
    int32_t height = 224;
    int32_t field = 0;
};

// One face through the transform. `fixed` is the
// screen position in the OSD's 4-bit fixed point (sceVu0FTOI4Vector).
struct RodFaceVertex {
    Vec4 eye{};
    Vec4 screen{};
    float q = 0, s = 0, t = 0;
    std::array<int32_t, 3> fixed{};
};
struct RodFace {
    int32_t index = 0;
    Vec4 normal{};
    std::array<RodFaceVertex, 4> vertices{};
    int32_t flag = 0;
};
struct RodTransform {
    float cx = 0, cy = 0, cz = 0;
    std::vector<RodFace> faces;
};

struct RodFaceDraw {
    bool edgeSmoothing = false;
    std::array<Vertex, 4> strip{};
};

// The five sends of a rod and the two of an extra pass.
enum class RodSendKind { RefractedFar, GrainSubtracted, GrainAdded, RefractedNearToFrame, RefractedNearToRefraction, Reflection, Grain };

Material rodMaterial(RodSendKind kind, bool edge, bool split, int32_t grainTexture, int32_t width, int32_t height);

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
    Rods(RodMesh mesh, const RodRecord& rodTemplate);

    std::vector<DepthNode> place(const RodsInput& input, const Mat4& view);
    void draw(DrawList& out, int32_t index, const Mat4& view, const Mat4& screen);
    void drawExtra(DrawList& out, int32_t pass);

    const RodRecord& rodTemplate() const { return m_template; }
    RodRecord& rodTemplate() { return m_template; }

    static Mat4 rodMatrix(int32_t i, int32_t ring, int32_t spin);
    static RodTransform transform(const RodRecord& rod, const Mat4& view, const Mat4& screen, const RodMesh& mesh);
    static float edgeTerm(const RodFace& face);
    static float depthKey(const Mat4& view, const Mat4& local) { return Matrix::apply(view, local[3])[2]; }

private:
    struct Placed {
        RodRecord record;
        float t = -1;
        bool split = false;
        RodTransform whole;
        float cx = 0, cy = 0;
        RodRecord a, b;
        RodTransform pieceA, pieceB;
    };

    RodMesh m_mesh;
    RodRecord m_template;
    RodsInput m_input;
    std::vector<DepthNode> m_list;
    std::array<Placed, 12> m_placed;
};

}
