#pragma once
#include "Scene/Clock/ClockState.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene {

struct CameraMatrices {
    Mat4 view{};
    Mat4 screen{};
};

// The frame's two matrices; the approach offset is added to the position's z and then decays.
struct Camera {
    static CameraMatrices matrices(ClockState& clock);
};


}
