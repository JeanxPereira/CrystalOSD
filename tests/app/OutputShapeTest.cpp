#include <cmath>

#include "../Check.hpp"
#include "App/Host/OutputShape.hpp"

int main() {
    using namespace app;
    CHECK(pictureAspect(640, true) == 640.0f / 480.0f);
    CHECK(pictureAspect(640, false) == 640.0f / 448.0f);
    CHECK(std::fabs(pictureAspect(854, true) - 16.0f / 9.0f) < 0.002f);

    CHECK((fitPicture({1920, 1080}, 4.0f / 3.0f) == Placement{240, 0, 1440, 1080}));
    CHECK((fitPicture({1920, 1080}, 640.0f / 448.0f) == Placement{188, 0, 1543, 1080}));
    CHECK((fitPicture({1920, 1080}, 16.0f / 9.0f) == Placement{0, 0, 1920, 1080}));
    CHECK((fitPicture({1000, 1000}, 4.0f / 3.0f) == Placement{0, 125, 1000, 750}));
    CHECK((fitPicture({3440, 1440}, 854.0f / 480.0f) == Placement{439, 0, 2562, 1440}));
    CHECK((fitPicture({1, 1}, 10.0f) == Placement{0, 0, 1, 1}));

    PanelState panel;
    panel.resolution = Resolution::Window;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{1440, 1080}));
    panel.tvAspect = false;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{1543, 1080}));
    panel.tvAspect = true;
    CHECK((outputFor(panel, {1920, 1080}, 854) == Size{1920, 1079}));

    panel.resolution = Resolution::Native;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{640, 448}));
    CHECK((outputFor(panel, {1920, 1080}, 854) == Size{854, 448}));
    panel.resolution = Resolution::Double;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{1280, 896}));
    panel.resolution = Resolution::Quadruple;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{2560, 1792}));
    CHECK((outputFor(panel, {1920, 1080}, 854) == Size{3416, 1792}));
    return 0;
}
