#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "Scene/DrawList.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Math/Ramp.hpp"

namespace scene {

struct Rect {
    std::array<int32_t, 4> colour{};
    int32_t x0 = 0, y0 = 0, u0 = 0, v0 = 0, x1 = 0, y1 = 0, u1 = 0, v1 = 0;
    int32_t z = 0, blend = 0, textured = 0;
};

struct RingRecord {
    int32_t alpha = 0, cx = 0, cy = 0, rx = 0, ry = 0, z = 0;
};

struct TubeConstants {
    float near = 0, turn = 0, scroll = 0, ripple = 0, scrollEnd = 0, turnEnd = 0, far = 0, radius = 0;
};

// The head's own state: what the head, overlay, bars and column keep between frames.
struct HeadState {
    Ramp greyRamp;
    std::array<int32_t, 3> greys{};
    Ramp vignetteRamp;
    RingRecord ring;
    Rect tint, blur, copy, fade, bars, column;
};

// Read-only inputs, owned by the state lane and the menus.
struct HeadInputs {
    int32_t width = 640, height = 224;
    int32_t mode = 0;
    int32_t overlayLevel = 0;
    uint32_t level = 0;
    int32_t counter = 0;
    int32_t item0 = 0;
    float proportionX = 1.0f, proportionY = 1.0f;
    std::array<int32_t, 4> clearColour{};
    TubeConstants tube;
};

struct RectDraw {
    Rect record;
    std::string name;
    TargetName target = TargetName::Display;
    Material material;
};

// The two packets of a rectangle record (HDD func_00233770), drawn as one sprite.
void drawRect(DrawList& out, const RectDraw& draw, int32_t width, int32_t height);

// Head (background, blur trips, copies, tint), overlay, trips after the rods,
// bars, column. Call order of a frame: head, [rods], overlay, tripsAfter, [pages], bars, column.
// The display is cleared with inputs.clearColour before the head's draws.
class FrameHead {
public:
    explicit FrameHead(const HeadState& state) : m_state(state) {}
    HeadState& state() { return m_state; }
    const HeadState& state() const { return m_state; }

    void head(DrawList& out, const HeadInputs& in, const Mat4& view, const Mat4& screen);
    void overlay(DrawList& out, const HeadInputs& in);
    void tripsAfter(DrawList& out, const HeadInputs& in);
    void bars(DrawList& out, const HeadInputs& in);
    void column(DrawList& out, const HeadInputs& in);

private:
    HeadState m_state;
};

}
