#pragma once
#include <array>
#include <cstdint>
#include <span>

#include "Scene/Math/Numeric.hpp"

namespace scene {

using Vec3 = std::array<float, 3>;
using Vec4 = std::array<float, 4>;
using Mat4 = std::array<Vec4, 4>;

// Row-vector matrices; a vector goes through the rows.
struct Matrix {
    static Mat4 identity() { return {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}; }

    static Vec4 apply(const Mat4& m, const Vec4& v) {
        Vec4 out{};
        for (int i = 0; i < 4; ++i)
            out[i] = m[0][i] * v[0] + m[1][i] * v[1] + m[2][i] * v[2] + m[3][i] * v[3];
        return out;
    }

    // Each row of b through a.
    static Mat4 multiply(const Mat4& a, const Mat4& b) {
        Mat4 out{};
        for (int r = 0; r < 4; ++r) out[r] = apply(a, b[r]);
        return out;
    }

    static Mat4 rotateX(const Mat4& m, int32_t angle) {
        const float c = cos16(angle), s = sin16(angle);
        return multiply(m, {{{1, 0, 0, 0}, {0, c, s, 0}, {0, -s, c, 0}, {0, 0, 0, 1}}});
    }
    static Mat4 rotateY(const Mat4& m, int32_t angle) {
        const float c = cos16(angle), s = sin16(angle);
        return multiply(m, {{{c, 0, -s, 0}, {0, 1, 0, 0}, {s, 0, c, 0}, {0, 0, 0, 1}}});
    }
    static Mat4 rotateZ(const Mat4& m, int32_t angle) {
        const float c = cos16(angle), s = sin16(angle);
        return multiply(m, {{{c, s, 0, 0}, {-s, c, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}});
    }
    static Mat4 move(const Mat4& m, float x, float y, float z) { return {m[0], m[1], m[2], apply(m, {x, y, z, 1})}; }

    static Vec3 normalize(const Vec3& v) {
        const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        const float inverse = 1.0f / length;
        return {v[0] * inverse, v[1] * inverse, v[2] * inverse};
    }
    static float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

    static Mat4 viewScreen(float scrz, float ax, float ay, float cx, float cy, float zmin, float zmax, float nearz, float farz) {
        const float range = -zmin + zmax;
        const float depth = -nearz + farz;
        const float az = farz * nearz * range / depth;
        const float cz = (-zmax * nearz + zmin * farz) / depth;
        const Mat4 m{{{scrz, 0, 0, 0}, {0, scrz, 0, 0}, {0, 0, 0, 1}, {0, 0, 1, 0}}};
        const Mat4 mt{{{ax, 0, 0, 0}, {0, ay, 0, 0}, {0, 0, az, 0}, {cx, cy, cz, 1}}};
        return multiply(mt, m);
    }

    static Mat4 rotate(const Mat4& m, const Vec4& angles) {
        return cameraRotateX(cameraRotateY(cameraRotateZ(m, angles[2]), angles[1]), angles[0]);
    }

    static Mat4 translate(const Mat4& m, const Vec4& t) {
        return {m[0], m[1], m[2], {m[3][0] + t[0], m[3][1] + t[1], m[3][2] + t[2], m[3][3]}};
    }

    static Vec4 subtract(const Vec4& a, const Vec4& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }

    static Mat4 camera(const Vec4& position, const Vec4& direction, const Vec4& up) {
        const Vec4 x = unit(outer(up, direction));
        const Vec4 z = unit(direction);
        const Vec4 y = outer(z, x);
        Mat4 out{};
        for (int i = 0; i < 3; ++i) out[i] = {x[i], y[i], z[i], 0.0f};
        for (int i = 0; i < 3; ++i) out[3][i] = -(out[0][i] * position[0] + out[1][i] * position[1] + out[2][i] * position[2]);
        out[3][3] = 1.0f;
        return out;
    }

    // The view matrix builder (HDD module_clock_238DC0): rotation X, Y, Z in radians, the three
    // vectors through it, then the camera matrix.
    static Mat4 viewMatrix(const Vec4& position, const Vec4& direction, const Vec4& up, const Vec4& rotation) {
        Mat4 m = identity();
        m = cameraRotateZ(cameraRotateY(cameraRotateX(m, rotation[0]), rotation[1]), rotation[2]);
        return camera(apply(m, position), apply(m, direction), apply(m, up));
    }

    // The three light directions negated and normalised become the columns; the fourth column is (0, 0, 0, 1).
    static Mat4 normalLight(const Vec4& l0, const Vec4& l1, const Vec4& l2) {
        const Vec4 rows[4] = {unit(negate(l0)), unit(negate(l1)), unit(negate(l2)), {0, 0, 0, 1}};
        Mat4 out{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) out[r][c] = rows[c][r];
        return out;
    }

    // True when no vertex is strictly inside min..max in x and y (scaled by w) and in w.
    static bool clipAll(const Vec4& min, const Vec4& max, const Mat4& m, std::span<const Vec4> vertices) {
        for (const Vec4& v : vertices) {
            const Vec4 p = apply(m, v);
            const float d[6] = {p[0] - min[0] * p[3], p[1] - min[1] * p[3], p[3] - min[3],
                                max[0] * p[3] - p[0], max[1] * p[3] - p[1], max[3] - p[3]};
            bool inside = true;
            for (float x : d) inside = inside && x > 0.0f;
            if (inside) return false;
        }
        return true;
    }

private:
    static Mat4 cameraRotateX(const Mat4& m, float radians) {
        const auto [s, c] = sineCosine(radians);
        return multiply({{{1, 0, 0, 0}, {0, c, s, 0}, {0, -s, c, 0}, {0, 0, 0, 1}}}, m);
    }
    static Mat4 cameraRotateY(const Mat4& m, float radians) {
        const auto [s, c] = sineCosine(radians);
        return multiply({{{c, 0, -s, 0}, {0, 1, 0, 0}, {s, 0, c, 0}, {0, 0, 0, 1}}}, m);
    }
    static Mat4 cameraRotateZ(const Mat4& m, float radians) {
        const auto [s, c] = sineCosine(radians);
        return multiply({{{c, s, 0, 0}, {-s, c, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}, m);
    }
    static Vec4 outer(const Vec4& a, const Vec4& b) {
        return {a[1] * b[2] - b[1] * a[2], a[2] * b[0] - b[2] * a[0],
                a[0] * b[1] - b[0] * a[1], 0.0f};
    }
    static Vec4 negate(const Vec4& v) { return {-v[0], -v[1], -v[2], -v[3]}; }
    static Vec4 unit(const Vec4& v) {
        const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        return {v[0] / length, v[1] / length, v[2] / length, 0.0f};
    }
};

}
