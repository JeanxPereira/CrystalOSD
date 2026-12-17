#pragma once
#include "Scene/Browser/ChromeData.hpp"
#include "Scene/Browser/DetailDraw.hpp"
#include "Scene/Browser/Flare.hpp"
#include "Scene/Browser/IconDraw.hpp"

namespace scene::browser {

struct BrowserData {
    ChromeData chrome;
    DetailConstants detail;
    FlareConstants flare;
    IconLightTables lights;
    float itemAngle = 0;
};

}
