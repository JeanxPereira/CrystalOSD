#include "Scene/Cold/ColdCamera.hpp"

#include <bit>

namespace scene {

namespace {

constexpr uint32_t kCameraOffsetBits = 0xC2C80000;
constexpr float kUnit = 1.0f;
constexpr int32_t kMode = 2;


}

ColdCameraOut coldCamera(const cold::CameraData& data, bool pal, uint32_t screenWidth, uint32_t screenHeight, uint32_t evenOddField) {
    ColdCameraOut out;
    out.scale = kUnit;
    out.proportions.ax = kUnit;
    out.proportions.ay = pal ? data.proportionPal : data.proportionNtsc;
    out.cameraOffset = std::bit_cast<float>(kCameraOffsetBits);
    out.mode = kMode;
    out.overlayLevel = 0;
    out.fade = data.fade;
    out.fade.colour[0] = 0;
    out.fade.colour[1] = 0;
    out.fade.colour[2] = 0;
    out.fade.x1 = static_cast<int32_t>(screenWidth << 4);
    out.fade.y1 = static_cast<int32_t>(screenHeight << 4);
    out.leaving = false;
    out.field = static_cast<int32_t>(evenOddField);
    return out;
}

}
