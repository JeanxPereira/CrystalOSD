#include "App/Host/OutputShape.hpp"

#include <algorithm>
#include <cmath>

namespace app {

float pictureAspect(int32_t frameWidth, bool tvPixels) { return float(frameWidth) / (tvPixels ? 480.0f : 448.0f); }

Placement fitPicture(Size window, float aspect) {
    double w = window.width, h = w / aspect;
    if (h > window.height) {
        h = window.height;
        w = h * aspect;
    }
    const uint32_t width = std::clamp<uint32_t>(uint32_t(std::lround(w)), 1, std::max<uint32_t>(window.width, 1));
    const uint32_t height = std::clamp<uint32_t>(uint32_t(std::lround(h)), 1, std::max<uint32_t>(window.height, 1));
    return {int32_t((window.width - std::min(width, window.width)) / 2), int32_t((window.height - std::min(height, window.height)) / 2), width, height};
}

Size outputFor(const PanelState& panel, Size window, int32_t frameWidth) {
    if (panel.resolution == Resolution::Window) {
        const Placement placed = fitPicture(window, pictureAspect(frameWidth, panel.tvAspect));
        return {std::max<uint32_t>(placed.width, 1), std::max<uint32_t>(placed.height, 2)};
    }
    uint32_t height = 448;
    if (panel.resolution == Resolution::Double) height = 896;
    else if (panel.resolution == Resolution::Quadruple) height = 1792;
    return {std::max<uint32_t>(1, uint32_t(std::lround(double(frameWidth) * height / 448.0))), height};
}

}
