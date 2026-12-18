#include "Scene/Opening/Fog.hpp"

#include <string>

#include "Scene/Math/Matrix.hpp"

namespace scene::opening {

namespace {

constexpr float kRadiusSquared = 5202.0f;
constexpr std::array<int32_t, 6> kTextures = {5, 3, 2, 5, 3, 2};

// The clip box at 0x002B0C20, the scroll step at 0x0036F990
constexpr uint32_t kStepBits = 0x38d1b717;
constexpr int32_t kCornerY = 1936 * 16;

}

Fog::Fog() {
    const float radius = std::sqrt(kRadiusSquared);
    const float centre = -5.1f;
    for (int i = 0; i < kPoints; ++i)
        for (int j = 0; j < kPoints; ++j) {
            const float x = static_cast<float>(j * 6) - 48.0f + 2.0f;
            const float y = static_cast<float>(i * 6) - 48.0f;
            const float dx = centre - (static_cast<float>(2 * j - 16) * 6.0f * 0.5f + 3.0f);
            const float dy = -(static_cast<float>(2 * i - 16) * 6.0f * 0.5f + 3.0f);
            const float d = std::sqrt(dx * dx + dy * dy);
            const float over = radius - d * 4.0f;
            float level = quotientOrMax(over * 96.0f, radius);
            level = level < 0 ? 0.0f : 127 < level ? 127.0f : level;
            const int32_t dark = toInt(level * 0.0f * 0.0078125f);
            const size_t at = static_cast<size_t>(j * kPoints + i);
            m_mesh[at] = {x, y, 134.0f, 1.0f};
            m_brightness[at] = {dark, dark, toInt(level * 128.0f * 0.0078125f), 0x80};
        }
}

void Fog::draw(const Mat4& worldToScreen, DrawList& out, const Screen& screen) {
    using V = Matrix;
    const float left = static_cast<float>(screen.cornerX());
    const Vec4 clipMin = {left, 1936.0f, 0.0f, 5.0f}, clipMax = {left + static_cast<float>(screen.width), 2160.0f, 0.0f, 16777215.0f};
    const int32_t cornerX = screen.cornerX() * 16;
    const float step = asFloat(kStepBits);
    for (int layer = 0; layer < 6; ++layer) {
        float scroll = m_offsets[layer] + (14.0f - static_cast<float>(layer)) * step * (static_cast<float>(layer) + 1.0f) * 0.5f;
        if (1 < scroll) scroll = scroll - 1.0f;
        m_offsets[layer] = scroll;
        const float drop = static_cast<float>(layer) * 5.0f;

        Material material;
        material.source = SourceKind::Texture;
        material.texture = kTextures[layer];
        material.coordinates = CoordinateKind::Projective;
        material.sampling = Sampling::Repeat;
        material.bilinear = true;
        material.blend = BlendOp::FixedAdd;
        material.blendConstant = 20;
        material.depthTest = DepthTest::GreaterEqual;
        material.depthWrite = false;
        material.gouraud = true;
        out.cut();
        out.state({"fog " + std::to_string(layer), TargetName::Display, PassTopology::Triangles, material, false});

        for (int row = 0; row < 16; ++row)
            for (int column = 0; column < 16; ++column) {
                const auto index = [&](int k) { return static_cast<size_t>((column + (k & 1)) * kPoints + row + (k >> 1)); };
                std::array<Vec4, 4> corners;
                for (int k = 0; k < 4; ++k) {
                    const Vec4& v = m_mesh[index(k)];
                    corners[k] = {v[0], v[1], v[2] - drop, v[3]};
                }
                if (V::clipAll(clipMin, clipMax, worldToScreen, corners)) continue;
                std::array<Vertex, 4> quad;
                for (int k = 0; k < 4; ++k) {
                    const Vec4 p = V::apply(worldToScreen, corners[k]);
                    const float q = quotientOrMax(1.0f, p[3]);
                    const int32_t sx = toInt(p[0] * q * 16.0f);
                    const int32_t sy = toInt(p[1] * q * 16.0f);
                    const int32_t sz = toInt(p[2] * q * 16.0f) >> 4;
                    const float across = (static_cast<float>(k >> 1) * 0.5f + static_cast<float>(row & 1) * 0.5f) * q;
                    const float along = (static_cast<float>(k & 1) * 0.5f + static_cast<float>(column & 1) * 0.5f - scroll) * q;
                    const int32_t level = m_brightness[index(k)][2];
                    Vertex& v = quad[k];
                    v.x = static_cast<float>(sx - cornerX) * 0.0625f;
                    v.y = static_cast<float>(sy - kCornerY) * 0.0625f;
                    v.z = static_cast<uint32_t>(sz) & 0xffffff;
                    v.u = along;
                    v.v = across;
                    v.q = q;
                    v.r = static_cast<uint8_t>(level < 0 ? (level + 3) >> 2 : level >> 2);
                    v.g = static_cast<uint8_t>(level * 2 / 5);
                    v.b = static_cast<uint8_t>(level);
                    v.a = 0x80;
                }
                out.strip(quad);
            }
    }
}


}
