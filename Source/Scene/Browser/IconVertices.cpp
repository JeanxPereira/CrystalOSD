#include "Scene/Browser/IconVertices.hpp"

#include <array>

#include "Scene/Browser/VuFloat.hpp"

namespace scene::browser {

namespace {

constexpr float kPositionScale = 0.0009765625f;
constexpr float kNormalScale = 0.000244140625f;

float rd(float x) { return vuRead(floatBits(x)); }
float mul(float a, float b) { return vuSat(rd(a) * rd(b)); }
float sub(float a, float b) { return vuSat(rd(a) - rd(b)); }
float madd(float acc, float a, float b) { return vuSat(rd(acc) + vuSat(rd(a) * rd(b))); }

// HDD OSD 0x002A6B10..0x002A7B40: every row of the matrix times one lane of the vector, a MUL then three MADDs.
Vec4 transform(const Mat4& m, const Vec4& v) {
    Vec4 out;
    for (size_t k = 0; k < 4; ++k) out[k] = madd(madd(madd(mul(m[0][k], v[0]), m[1][k], v[1]), m[2][k], v[2]), m[3][k], v[3]);
    return out;
}

}

Mat4 iconClip(const Mat4& vp, const Mat4& world) {
    Mat4 out;
    for (size_t i = 0; i < 4; ++i) out[i] = transform(vp, world[i]);
    return out;
}

// HDD OSD 0x002A6B10..0x002A7B40: the position is the weighted sum of the shapes, the colour is the vertex colour times the lit colour
// (the alpha too for 1, 2 and 4 shapes, the lit alpha alone for 6 and 8), a triangle is dropped when the z of (cur - prev2) x (prev1 - prev2)
// less the bias has its sign bit set.
void iconVertices(const IconMesh& mesh, const IconShade& shade, float offsetX, float offsetY, std::vector<Vertex>& out) {
    const size_t shapes = mesh.shapes;
    if (shapes != 1 && shapes != 2 && shapes != 4 && shapes != 6 && shapes != 8) return;
    std::array<Vec4, 2> previous{};
    for (size_t v = 0; v < mesh.vertexCount; ++v) {
        Vec4 position{};
        for (size_t s = 0; s < shapes; ++s) {
            const size_t p = (v * shapes + s) * 3;
            const Vec4 shape{static_cast<float>(mesh.positions[p]) * kPositionScale, static_cast<float>(mesh.positions[p + 1]) * kPositionScale,
                             static_cast<float>(mesh.positions[p + 2]) * kPositionScale, 1.0f};
            for (size_t k = 0; k < 4; ++k) position[k] = shapes == 1 ? shape[k] : s == 0 ? mul(shape[k], shade.weights[0]) : madd(position[k], shape[k], shade.weights[s]);
        }
        const size_t n = v * 3, t = v * 2, c = v * 4;
        const Vec4 normal{static_cast<float>(mesh.normals[n]) * kNormalScale, static_cast<float>(mesh.normals[n + 1]) * kNormalScale,
                          static_cast<float>(mesh.normals[n + 2]) * kNormalScale, 1.0f};
        const float u = static_cast<float>(mesh.uvs[t]) * kNormalScale, w = static_cast<float>(mesh.uvs[t + 1]) * kNormalScale;
        const Vec4 colour{static_cast<float>(mesh.colours[c]), static_cast<float>(mesh.colours[c + 1]), static_cast<float>(mesh.colours[c + 2]),
                          static_cast<float>(mesh.colours[c + 3])};

        const Vec4 clip = transform(shade.clip, position);
        const float q = vuSat(quotientOrMax(1.0f, rd(clip[3])));
        Vec4 screen;
        for (size_t k = 0; k < 4; ++k) screen[k] = mul(clip[k], q);

        Vec4 light = transform(shade.normal, normal);
        for (float& l : light) l = vuSat(rd(l) > 0.0f ? rd(l) : 0.0f);
        const Vec4 lit = transform(shade.colour, light);
        Vec4 shaded;
        for (size_t k = 0; k < 4; ++k) shaded[k] = k == 3 && shapes >= 6 ? lit[3] : mul(colour[k], lit[k]);
        for (float& s : shaded) s = vuSat(rd(s) < 255.0f ? rd(s) : 255.0f);

        Vertex vertex;
        vertex.x = static_cast<float>(static_cast<uint32_t>(toInt(rd(screen[0]) * 16.0f)) & 0xffffu) / 16.0f - offsetX;
        vertex.y = static_cast<float>(static_cast<uint32_t>(toInt(rd(screen[1]) * 16.0f)) & 0xffffu) / 16.0f - offsetY;
        vertex.z = (static_cast<uint32_t>(toInt(rd(screen[2]) * 16.0f)) >> 4) & 0xffffffu;
        vertex.u = mul(u, q);
        vertex.v = mul(w, q);
        vertex.q = mul(1.0f, q);
        vertex.r = static_cast<uint8_t>(toInt(rd(shaded[0])));
        vertex.g = static_cast<uint8_t>(toInt(rd(shaded[1])));
        vertex.b = static_cast<uint8_t>(toInt(rd(shaded[2])));
        vertex.a = static_cast<uint8_t>(toInt(rd(shaded[3])));
        out.push_back(vertex);

        if (v % 3 == 2) {
            const float ax = sub(screen[0], previous[1][0]), ay = sub(screen[1], previous[1][1]);
            const float bx = sub(previous[0][0], previous[1][0]), by = sub(previous[0][1], previous[1][1]);
            const float z = mul(sub(sub(mul(ax, by), mul(bx, ay)), shade.cullBias), 1.0f);
            if ((floatBits(z) >> 31) != 0) out.resize(out.size() - 3);
        }
        previous[1] = previous[0];
        previous[0] = screen;
    }
}

}
