#pragma once
#include <span>
#include <vector>

#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::browser {

struct IconShade {
    Mat4 clip{}, normal{}, colour{};
    std::span<const float> weights;
    float cullBias = 0;
};

Mat4 iconClip(const Mat4& vp, const Mat4& world);
void iconVertices(const IconMesh& mesh, const IconShade& shade, float offsetX, float offsetY, std::vector<Vertex>& out);

}
