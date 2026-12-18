#pragma once
#include <cstdint>

#include "App/Debug/DebugPanel.hpp"

namespace app {

struct Size {
    uint32_t width = 0, height = 0;
    bool operator==(const Size&) const = default;
};

struct Placement {
    int32_t x = 0, y = 0;
    uint32_t width = 0, height = 0;
    bool operator==(const Placement&) const = default;
};

constexpr int32_t kWideFrameWidth = 854;
constexpr int32_t kMaxFrameWidth = 2048;

// The frame width the panel's picture asks for in this window: 640, 854 for 16:9, or for "fill" the even width that makes the picture the window's shape on 480 lines.
int32_t frameWidthFor(const PanelState& panel, Size window);

// The shown picture's width over its height: the frame width on 480 TV lines, or on the square 448 of the console's fields.
float pictureAspect(int32_t frameWidth, bool tvPixels);

// The largest rectangle of that aspect inside the window, centred, in whole pixels.
Placement fitPicture(Size window, float aspect);

// Where the picture is shown in the window: the fitted rectangle, or the whole window when 16:9 or "fill" leaves at most one pixel on each side.
Placement placementFor(const PanelState& panel, Size window, int32_t frameWidth);

// The frame's pixel size: "window" draws the picture at the size it is shown at; the others scale the 448-line frame.
Size outputFor(const PanelState& panel, Size window, int32_t frameWidth);

}
