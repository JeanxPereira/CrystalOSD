#include "Scene/Clock/Camera.hpp"

namespace scene {

// The screen matrix, the view matrix with the approach offset added to the position's z, the offset's decay.
CameraMatrices Camera::matrices(ClockState& clock) {
    using M = Matrix;
    CameraMatrices out;
    out.screen = M::viewScreen(512.0f, clock.proportions.ax, clock.proportions.ay, 2048.0f, 2048.0f, 1.0f, clock.zmax, 1.0f, 65536.0f);
    Vec4 position = clock.position;
    const float offset = clock.cameraOffset;
    position[2] = position[2] + offset;
    out.view = M::viewMatrix(position, clock.direction, clock.up, clock.rotation);
    clock.cameraOffset = offset * clock.cameraFactor;
    return out;
}


}
