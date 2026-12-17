#include "Scene/Cold/ColdStart.hpp"

#include <optional>
#include <type_traits>

#include "Scene/Math/Numeric.hpp"
#include "Scene/Cold/ColdCamera.hpp"
#include "Scene/Cold/ColdConfig.hpp"
#include "Scene/Cold/ColdFont.hpp"
#include "Scene/Cold/ColdRamps.hpp"
#include "Scene/Cold/ColdState.hpp"
#include "Scene/Cold/ColdTime.hpp"

namespace scene {

namespace {

constexpr int32_t kHandoffCode = 0x64;
constexpr float kScreenDistance = 512.0f;
constexpr float kScreenCentre = 2048.0f;
constexpr float kScreenMinZ = 1.0f;
constexpr float kScreenNear = 1.0f;
constexpr float kScreenFar = 65536.0f;

}

// HDD OSD 1.10U 0x225DB0 module_clock_init_resources and the thread set-up, in the order of its calls
ColdStartOut coldStart(const ColdAssets& assets, const ColdInputs& in) {
    const RoundTowardZero truncating;
    const MenuData& menuData = *assets.menus;
    const cold::ColdData& d = *assets.data;
    const ColdCameraOut camera = coldCamera(d.camera, in.pal, in.screenWidth, in.screenHeight, in.field);
    const ColdTimeOut time = coldTime(d.time, in.rtc, in.timeZone, in.summerTime, in.pal);
    const ColdLengths lengths = coldLengths(in.pal);
    const ColdSettingsWords words = coldSettingsWords(menuData, in);
    const int32_t videoMode = in.pal ? 2 : 1;
    const ColdConfigOut config = coldConfig(menuData, words, videoMode, lengths, time);
    const ColdStateOut state = coldState(d.state, lengths, time.time, in.randState);

    ColdStartOut out;
    ClockInputs& c = out.clock;
    ClockState& s = c.state;
    s.time = time.time;
    s.eased = state.eased;
    s.state = state.rods;
    s.appearance = state.appearance;
    s.colours = state.colours;
    s.cycleCounters = state.cycle;
    s.cycleTables = state.cycleTables;
    s.logicConstants = state.logicConstants;
    s.scene = {camera.scale, camera.leaving ? 1 : 0, camera.field};
    s.scaleTarget = d.start.scaleTarget;
    s.scaleFactor = d.start.scaleFactor;
    s.timeFilled = time.timeFilled ? 1 : 0;
    s.spin = 0;
    s.mode = camera.mode;
    s.level = 0;
    s.overlayLevel = camera.overlayLevel;
    s.vignetteRamp = lengths.vignette;
    s.vignetteLength = lengths.vignetteLength;
    s.menuRamp = lengths.menu;
    s.tail = lengths.tail;
    s.counter = 0;
    s.proportions = camera.proportions;
    s.position = d.start.position;
    s.direction = d.start.direction;
    s.up = d.start.up;
    s.rotation = d.start.rotation;
    s.cameraOffset = camera.cameraOffset;
    s.zmax = d.start.zmax;
    s.cameraFactor = d.start.cameraFactor;

    HeadState& h = c.head;
    h.greyRamp = lengths.grey;
    h.greys = d.start.greys;
    h.vignetteRamp = lengths.vignette;
    h.ring = d.start.ring;
    h.tint = d.start.tint;
    h.blur = d.start.blur;
    h.copy = d.start.copy;
    h.fade = camera.fade;
    h.bars = d.start.bars;
    h.column = d.start.column;

    c.rodTemplate = d.start.rodTemplate;
    c.orbs.rings = state.rings;
    c.orbs.spriteFade = state.spriteFade;
    c.mesh = assets.mesh;
    c.constants.clearColour = d.start.clearColour;
    c.constants.firstDisplayClear = {0, 0, 0, 0};
    c.constants.tube = d.start.tube;
    c.constants.minuteFactor = d.start.orbConstants[0];
    c.constants.fractionEasing = d.start.orbConstants[1];
    c.constants.orbColour = d.start.orbColour;
    c.constants.hasEntryData = true;
    c.constants.wide = in.wide ? 1 : 0;
    c.constants.orbRandom = state.orbRandom;
    c.constants.orbColours = d.start.orbColours;
    c.constants.width = static_cast<int32_t>(in.screenWidth);
    c.constants.height = static_cast<int32_t>(in.screenHeight);

    const int32_t screenCode = in.wide ? kHandoffCode : static_cast<int32_t>(in.screenCode);
    TextRamps& ramps = c.text.ramps;
    ramps.config = lengths.config;
    ramps.mainMenu = lengths.mainMenu;
    ramps.version = lengths.version;
    ramps.dialogClosing = d.start.dialogClosing;
    ramps.firstRun = d.start.firstRun;
    ramps.dialog = rampSet({}, lengths.tail);
    ramps.lead = lengths.menuShort;
    ramps.body = lengths.body;
    ramps.panel7 = d.start.panel7;
    ramps.panel8On = d.start.panel8On;
    ramps.panel8 = d.start.panel8;
    ramps.adjustRow = 0;
    c.text.settings = {config.items[13], config.items[14], config.param, videoMode};

    if (assets.font) {
        const ColdFontOut font = coldFont(assets.menus, assets.text, assets.font, in.pal, in.gsAllocator);
        c.text.cache = font.cache;
        c.text.font = font.state;
        c.font = assets.font;
        c.textData = assets.text;
        c.menuData = assets.menus;
    }

    MenusInputs menus;
    MenusState& m = menus.menus;
    m.options = coldOptions(menuData);
    m.page = config.page;
    m.entries = config.entries;
    m.mainMenu = config.menu;
    m.versionRamp = lengths.version;
    m.version.title = d.start.versionRecord.title;
    m.version.count = d.start.versionRecord.count;
    m.version.shown = d.start.versionRecord.shown;
    m.versionList = {{0x62, "Unknown", 1, 0}, {0x5a, d.start.browserVersion, 0, 3}, {0x66, "1.30", 0, 5}};
    m.dialogRamp = d.start.dialogClosing;
    m.firstRunRamp = d.start.firstRun;
    m.pagePointers = config.pages;
    m.entryActive = d.start.entryActive;
    m.menuLengths = {lengths.menuShort, lengths.menuLong, lengths.one};
    m.listConstants = {d.start.listConstants[0], d.start.listConstants[1], d.start.listConstants[2], d.start.listConstants[3]};
    m.screenCode = screenCode;
    for (uint32_t i = 0; i < 6; ++i) m.adjustFields[i] = {d.start.adjustFields[i].item, d.start.adjustFields[i].lowest, d.start.adjustFields[i].highest};
    m.configGate = d.start.configGate;
    m.listFade = {d.start.listFade[0], d.start.listFade[1], d.start.listFade[2]};
    m.body = lengths.body;
    m.videoMode = videoMode;

    CubeState& cube = menus.cubes;
    cube.ramp = lengths.cube;
    cube.list = {d.start.cubeList.pulse, d.start.cubeList.words[0], d.start.cubeList.words[1], d.start.cubeList.words[2], d.start.cubeList.words[3], d.start.cubeList.words[4]};
    cube.colours = {d.start.cubeColours[0], d.start.cubeColours[1], d.start.cubeColours[2]};
    cube.record = d.start.cubeRecord;
    cube.constants = d.start.cubeConstants;
    cube.centreFactors = {d.start.centreFactors[0], d.start.centreFactors[1]};
    cube.view = Matrix::identity();
    cube.screen = Matrix::viewScreen(kScreenDistance, camera.proportions.ax, camera.proportions.ay, kScreenCentre, kScreenCentre, kScreenMinZ, d.start.zmaxScreen, kScreenNear, kScreenFar);
    cube.layerClear = d.start.layerClear;
    cube.added = d.start.added;
    cube.half = d.start.half;
    cube.chain = d.start.chain;
    menus.cubeMesh = assets.cubeMesh;
    menus.items = config.items;
    c.menus = std::move(menus);

    FrameInputs& f = out.frame;
    f.time = time.time;
    f.field = camera.field;
    f.displayIndex = 0;
    f.item0 = config.items[0];
    f.items = {config.items[6], config.items[7], config.items[8], config.items[9], config.items[10], config.items[11]};
    f.menu.disc = screenCode;
    f.menu.configDirty = std::array<int32_t, 3>{0, 0, 0};
    f.menu.rtcMirror = std::array<int32_t, 6>{in.rtc.year, in.rtc.month, in.rtc.day, in.rtc.hour, in.rtc.minute, in.rtc.second};
    f.menu.mechaconParam = std::array<uint32_t, 2>{config.param, words.date};
    f.configItems = config.items;
    return out;
}


}
