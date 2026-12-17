#include "Scene/Program/ElfRecords.hpp"
#include "Scene/Program/Loaders.hpp"

namespace scene {

namespace {

constexpr uint32_t kFadeRecord = 0x2B5F30;
constexpr uint32_t kProportionPal = 0x36FB84;
constexpr uint32_t kProportionNtsc = 0x36FB88;

constexpr uint32_t kZoneTable = 0x2AD988;
constexpr uint32_t kZoneCount = 0x2AE5A0;
constexpr uint32_t kFrameRateNtsc = 0x36FC34;

constexpr uint32_t kState = 0x404F70;
constexpr uint32_t kEased = 0x370A98;
constexpr uint32_t kAppearance = 0x2B5640;
constexpr uint32_t kColours = 0x2B5600;
constexpr uint32_t kCounters = 0x370268;
constexpr uint32_t kTables = 0x2B5570;
constexpr uint32_t kConstants = 0x36FBCC;
constexpr uint32_t kColourOthers = 0x2B5650;
constexpr uint32_t kColourCurrent = 0x2B5660;
constexpr uint32_t kRodStride = 0x30;
constexpr uint32_t kProgressTarget = 0x270;
constexpr uint32_t kAccentFrame = 0x280;
constexpr uint32_t kCurrentTarget = 0x290;

constexpr uint32_t kScaleTarget = 0x370294;
constexpr uint32_t kScaleFactor = 0x36FC10;
constexpr uint32_t kPosition = 0x2B2190;
constexpr uint32_t kDirection = 0x2B21A0;
constexpr uint32_t kUp = 0x2B21B0;
constexpr uint32_t kRotation = 0x2B21C0;
constexpr uint32_t kZmax = 0x36FB8C;
constexpr uint32_t kCameraFactor = 0x36FB90;
constexpr uint32_t kGreys = 0x370AA8;
constexpr uint32_t kRingRecord = 0x2B5F70;
constexpr uint32_t kTint = 0x2B21E0;
constexpr uint32_t kBlur = 0x2B6120;
constexpr uint32_t kCopy = 0x2B6060;
constexpr uint32_t kBars = 0x2B2220;
constexpr uint32_t kColumn = 0x2B2500;
constexpr uint32_t kTemplate = 0x2B5490;
constexpr uint32_t kClearColour = 0x2B21D0;
constexpr uint32_t kTube = 0x36FC14;
constexpr uint32_t kOrbConstants = 0x36FBDC;
constexpr uint32_t kOrbColour = 0x2B5670;
constexpr uint32_t kOrbColours = 0x2B5680;
constexpr uint32_t kDialogClosing = 0x2B46B8;
constexpr uint32_t kFirstRun = 0x2B46D0;
constexpr uint32_t kPanel7 = 0x2B2E00;
constexpr uint32_t kPanel8On = 0x370140;
constexpr uint32_t kVersionRecord = 0x2B2FE8, kBrowserVersion = 0x370680;
constexpr uint32_t kPanel8 = 0x37013C;
constexpr uint32_t kEntryActive = 0x3702C8;
constexpr uint32_t kListConstants = 0x36FC00;
constexpr uint32_t kAdjustFields = 0x2B2580;
constexpr uint32_t kConfigGate = 0x370300;
constexpr uint32_t kListFade = 0x37029C;
constexpr uint32_t kCubeList = 0x3702A8;
constexpr uint32_t kCubeColours = 0x2B5750;
constexpr uint32_t kCubeRecord = 0x2B5AF0;
constexpr uint32_t kCubeConstants = 0x36FBE8;
constexpr uint32_t kCentreFactors = 0x36FC50;
constexpr uint32_t kLayerClear = 0x2B5CC0;
constexpr uint32_t kAddRecord = 0x2B5FE0;
constexpr uint32_t kHalfRecord = 0x2B6020;
constexpr uint32_t kChainRecord = 0x2B60E0;
constexpr uint32_t kZmaxScreen = 0x36FC0C;

int32_t byteAt(const ProgramImage& program, uint32_t address) {
    return static_cast<int32_t>((program.word(address & ~3u) >> (8 * (address & 3u))) & 0xFF);
}

TubeConstants tubeAt(const ProgramImage& p, uint32_t a) {
    return {p.single(a), p.single(a + 4), p.single(a + 8), p.single(a + 12), p.single(a + 16), p.single(a + 20), p.single(a + 24), p.single(a + 28)};
}

cold::CameraData loadCamera(const ProgramImage& p) {
    cold::CameraData d;
    d.fade = rectAt(p, kFadeRecord);
    d.proportionPal = p.single(kProportionPal);
    d.proportionNtsc = p.single(kProportionNtsc);
    return d;
}

cold::TimeData loadTime(const ProgramImage& p) {
    cold::TimeData d;
    const int32_t count = p.integer(kZoneCount);
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t entry = kZoneTable + static_cast<uint32_t>(i) * 0x18;
        d.zones.push_back({static_cast<int16_t>(p.word(entry) & 0xFFFF), byteAt(p, entry + 2)});
    }
    d.frameRateNtsc = p.single(kFrameRateNtsc);
    return d;
}

cold::StateData loadState(const ProgramImage& p) {
    cold::StateData d;
    d.logicConstants = {p.single(kConstants), p.single(kConstants + 4), p.single(kConstants + 8)};
    for (uint32_t i = 0; i < 6; ++i) d.cycleBase[i] = colourAt(p, kTables + 16 * i);
    for (uint32_t i = 0; i < 3; ++i) d.cycleAccent[i] = colourAt(p, kTables + 0x60 + 16 * i);
    d.colours = {colourAt(p, kColours), colourAt(p, kColours + 0x10), colourAt(p, kColours + 0x20), colourAt(p, kColours + 0x30)};
    for (uint32_t i = 0; i < 5; ++i) d.counters[i] = p.integer(kCounters + 4 * i);
    d.easedProgress = p.single(kEased + 4);
    d.easedFraction = p.single(kEased + 8);
    for (uint32_t i = 0; i < 12; ++i) {
        const uint32_t at = kState + 0x10 + kRodStride * i;
        d.rods[i] = {p.single(at), p.single(at + 4), colourAt(p, at + 0x10), colourAt(p, at + 0x20)};
    }
    d.progressTarget = p.single(kState + kProgressTarget);
    d.accentFrame = colourAt(p, kState + kAccentFrame);
    d.currentTarget = colourAt(p, kState + kCurrentTarget);
    for (uint32_t i = 0; i < 3; ++i) d.appearance[i] = p.integer(kAppearance + 4 + 4 * i);
    d.colourOthers = colourAt(p, kColourOthers);
    d.colourCurrent = colourAt(p, kColourCurrent);
    return d;
}

cold::StartData loadStart(const ProgramImage& p) {
    cold::StartData d;
    d.scaleTarget = p.single(kScaleTarget);
    d.scaleFactor = p.single(kScaleFactor);
    d.position = vec4At(p, kPosition);
    d.direction = vec4At(p, kDirection);
    d.up = vec4At(p, kUp);
    d.rotation = vec4At(p, kRotation);
    d.zmax = p.single(kZmax);
    d.cameraFactor = p.single(kCameraFactor);
    for (uint32_t i = 0; i < 3; ++i) d.greys[i] = p.integer(kGreys + 4 * i);
    d.ring = {p.integer(kRingRecord), p.integer(kRingRecord + 4), p.integer(kRingRecord + 8), p.integer(kRingRecord + 12), p.integer(kRingRecord + 16), p.integer(kRingRecord + 20)};
    d.tint = rectAt(p, kTint);
    d.blur = rectAt(p, kBlur);
    d.copy = rectAt(p, kCopy);
    d.bars = rectAt(p, kBars);
    d.column = rectAt(p, kColumn);
    d.rodTemplate = rodRecordAt(p, kTemplate);
    d.clearColour = colourAt(p, kClearColour);
    d.tube = tubeAt(p, kTube);
    d.orbConstants = {p.single(kOrbConstants), p.single(kOrbConstants + 4)};
    d.orbColour = colourAt(p, kOrbColour);
    for (uint32_t k = 0; k < kOrbCount; ++k) d.orbColours[k] = colourAt(p, kOrbColours + 16 * k);
    d.dialogClosing = rampAt(p, kDialogClosing);
    d.firstRun = rampAt(p, kFirstRun);
    d.panel7 = p.integer(kPanel7);
    d.panel8On = p.integer(kPanel8On);
    d.panel8 = p.integer(kPanel8);
    d.versionRecord = {p.integer(kVersionRecord), p.integer(kVersionRecord + 8), p.integer(kVersionRecord + 12)};
    d.browserVersion = p.string(kBrowserVersion);
    d.entryActive = p.integer(kEntryActive);
    d.listConstants = {p.single(kListConstants), p.single(kListConstants + 4), p.single(kListConstants + 8), p.single(kListConstants + 12)};
    for (uint32_t i = 0; i < 6; ++i) d.adjustFields[i] = {p.integer(kAdjustFields + 12 * i), p.integer(kAdjustFields + 12 * i + 4), p.integer(kAdjustFields + 12 * i + 8)};
    d.configGate = p.integer(kConfigGate);
    for (uint32_t i = 0; i < 3; ++i) d.listFade[i] = p.integer(kListFade + 4 * i);
    d.cubeList.pulse = p.single(kCubeList);
    for (uint32_t i = 0; i < 5; ++i) d.cubeList.words[i] = p.integer(kCubeList + 4 + 4 * i);
    d.cubeColours = {colourAt(p, kCubeColours), colourAt(p, kCubeColours + 16), colourAt(p, kCubeColours + 32)};
    d.cubeRecord = rodRecordAt(p, kCubeRecord);
    for (uint32_t i = 0; i < 6; ++i) d.cubeConstants[i] = p.single(kCubeConstants + 4 * i);
    d.centreFactors = {p.single(kCentreFactors), p.single(kCentreFactors + 4)};
    d.zmaxScreen = p.single(kZmaxScreen);
    d.layerClear = colourAt(p, kLayerClear);
    d.added = rectAt(p, kAddRecord);
    d.half = rectAt(p, kHalfRecord);
    d.chain = rectAt(p, kChainRecord);
    return d;
}

}

cold::ColdData loadColdData(const ProgramImage& program) {
    return {loadCamera(program), loadTime(program), loadState(program), loadStart(program)};
}

}
