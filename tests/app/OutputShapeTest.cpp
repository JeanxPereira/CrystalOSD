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
    panel.picture = Picture::Square640x448;
    CHECK((outputFor(panel, {1920, 1080}, 640) == Size{1543, 1080}));
    panel.picture = Picture::Tv4x3;
    CHECK((outputFor(panel, {1920, 1080}, 854) == Size{1920, 1079}));
    panel.picture = Picture::Wide16x9;
    CHECK((outputFor(panel, {1920, 1080}, 854) == Size{1920, 1080}));
    CHECK((placementFor(panel, {1920, 1080}, 854) == Placement{0, 0, 1920, 1080}));
    CHECK((outputFor(panel, {1000, 1000}, 854) == Size{1000, 562}));
    panel.picture = Picture::Fill;
    CHECK((outputFor(panel, {3440, 1440}, 1146) == Size{3440, 1440}));
    CHECK((placementFor(panel, {2560, 1600}, 768) == Placement{0, 0, 2560, 1600}));
    CHECK((placementFor(panel, {1000, 1000}, 640) == Placement{0, 125, 1000, 750}));
    panel.picture = Picture::Tv4x3;

    const auto widthOf = [&](Picture picture, uint32_t w, uint32_t h) {
        PanelState shown;
        shown.picture = picture;
        return frameWidthFor(shown, {w, h});
    };
    CHECK(widthOf(Picture::Tv4x3, 3440, 1440) == 640);
    CHECK(widthOf(Picture::Square640x448, 3440, 1440) == 640);
    CHECK(widthOf(Picture::Wide16x9, 800, 600) == 854);
    CHECK(widthOf(Picture::Fill, 1920, 1200) == 768);
    CHECK(widthOf(Picture::Fill, 2560, 1600) == 768);
    CHECK(widthOf(Picture::Fill, 1920, 1080) == 854);
    CHECK(widthOf(Picture::Fill, 3440, 1440) == 1146);
    CHECK(widthOf(Picture::Fill, 2560, 1080) == 1138);
    CHECK(widthOf(Picture::Fill, 1280, 896) == 686);
    CHECK(widthOf(Picture::Fill, 1280, 1024) == 640);
    CHECK(widthOf(Picture::Fill, 700, 900) == 640);
    CHECK(widthOf(Picture::Fill, 10000, 100) == 2048);
    CHECK(widthOf(Picture::Fill, 0, 0) == 640);
    for (uint32_t w = 300; w < 6000; w += 37) CHECK(widthOf(Picture::Fill, w, 1000) % 2 == 0);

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
