#pragma once
#include <cstdint>
#include <utility>

#include "Scene/Math/Matrix.hpp"
#include "Scene/Clock/Rods.hpp"

namespace scene {

// The rods' emitters, shared with the cubes.
struct RodEmitters {
    using M = Matrix;
    static constexpr float kTenth = 0.1f, kNineTenths = 0.9f, kAlmostOne = 0.99f, kInward = 0.95f;
    static bool truthy(float x) { return x == x && x != 0.0f; }
    const RodsInput& input;

    static uint32_t depthOfFixed(int32_t fixed) { return static_cast<uint32_t>(static_cast<int64_t>(static_cast<float>(fixed))) & 0xffffff; }
    Vertex position(const RodFaceVertex& v) const {
        Vertex out;
        out.x = static_cast<float>(v.fixed[0] - ((0x800 - (input.width >> 1)) << 4)) / 16.0f;
        out.y = static_cast<float>(v.fixed[1] - ((0x800 - (input.height >> 1)) << 4)) / 16.0f;
        out.z = depthOfFixed(v.fixed[2]);
        out.q = 0;
        return out;
    }
    static void paint(Vertex& v, int32_t r, int32_t g, int32_t b, int32_t a) {
        v.r = static_cast<uint8_t>(r);
        v.g = static_cast<uint8_t>(g);
        v.b = static_cast<uint8_t>(b);
        v.a = static_cast<uint8_t>(a);
    }

    // "Refracted emitter"; HDD OSD clamps the coordinates to the screen.
    RodFaceDraw refracted(const RodFace& face, const RodRecord& rod, float cx, float cy, int32_t extra) const {
        const float edge = Rods::edgeTerm(face);
        int32_t bright = toInt(rod.strength * 10.0f * edge * edge * edge * edge);
        if (kNineTenths < edge) {
            const int32_t angle = s16(toInt((1.0f - edge) * 32768.0f / kTenth));
            bright = toInt(static_cast<float>(static_cast<double>(bright)) * ((1.0f - cos16(angle)) * 0.5f));
        }
        const auto channel = [&](int32_t base) { const int32_t value = bright + base + extra; return value < 0x100 ? value : 0xff; };
        const auto clampTo = [](int32_t value, int32_t top) { return value < 0 ? 0 : value > top ? top : value; };
        RodFaceDraw draw{!(kAlmostOne < edge), {}};
        const float halfW = static_cast<float>(static_cast<double>(input.width / 2)), halfH = static_cast<float>(static_cast<double>(input.height / 2));
        const float half = static_cast<float>(static_cast<double>(input.field)) * 0.5f;
        for (size_t k = 0; k < 4; ++k) {
            const RodFaceVertex& vertex = face.vertices[k];
            const float push = face.normal[0] * 1000.0f * vertex.q * rod.refraction;
            const float u = (vertex.screen[0] - 2048.0f - cx) * kInward + cx - push;
            const float lift = face.normal[1] * 500.0f * vertex.q * rod.refraction;
            const float v = (vertex.screen[1] - 2048.0f - cy) * kInward + cy - lift;
            const int32_t ui = clampTo(toInt((halfW + u) * 16.0f), input.width * 16);
            const int32_t vi = clampTo(toInt((halfH + v - half) * 16.0f), input.height * 16);
            Vertex& out = draw.strip[k];
            out = position(vertex);
            out.u = static_cast<float>(ui) / 16.0f;
            out.v = static_cast<float>(vi) / 16.0f;
            out.q = 1.0f;
            paint(out, channel(rod.base[0]), channel(rod.base[1]), channel(rod.base[2]), 0x80);
        }
        return draw;
    }

    // "Textured emitter".
    RodFaceDraw textured(const RodFace& face, const Colour& colour, float ds, float dt) const {
        RodFaceDraw draw{false, {}};
        for (size_t k = 0; k < 4; ++k) {
            const RodFaceVertex& vertex = face.vertices[k];
            Vertex& out = draw.strip[k];
            out = position(vertex);
            out.u = (vertex.s + ds) * vertex.q;
            out.v = (vertex.t + dt) * vertex.q;
            out.q = vertex.q;
            paint(out, colour[0], colour[1], colour[2], colour[3]);
        }
        return draw;
    }

    // "The reflection emitter".
    RodFaceDraw reflected(const RodFace& face, const Colour& colour, bool edgeSmoothing = false) const {
        RodFaceDraw draw{edgeSmoothing, {}};
        const Vec3 normal{face.normal[0], face.normal[1], face.normal[2]};
        for (size_t k = 0; k < 4; ++k) {
            const RodFaceVertex& vertex = face.vertices[k];
            const Vec3 eye = M::normalize({vertex.eye[0], vertex.eye[1], vertex.eye[2]});
            const float d = M::dot(eye, normal);
            const float twice = d + d;
            const float amount = twice < 0 ? -twice : twice;
            const float r0 = eye[0] + face.normal[0] * amount;
            const float r1 = eye[1] + face.normal[1] * amount;
            Vertex& out = draw.strip[k];
            out = position(vertex);
            out.u = static_cast<float>(toUnsigned((r0 + 1.0f) * 512.0f)) / 16.0f;
            out.v = static_cast<float>(toUnsigned((r1 + 1.0f) * 256.0f)) / 16.0f;
            out.q = 1.0f;
            paint(out, colour[0], colour[1], colour[2], colour[3]);
        }
        return draw;
    }

    // "Texture offsets handed to the textured emitter".
    static std::pair<float, float> offsets(const RodRecord& rod, const RodFace& face, float lift, bool paired) {
        const float stepped = static_cast<float>(static_cast<double>(rod.number) * kTenth) + static_cast<float>(static_cast<double>(face.index) * kTenth);
        if (!paired) return {stepped, truthy(lift) ? stepped + lift : stepped};
        return {stepped + rod.pair[0], truthy(lift) ? stepped + rod.pair[1] + lift : stepped + rod.pair[1]};
    }
};

}
