#include "Scene/Program/Loaders.hpp"

namespace scene {

namespace {

constexpr uint32_t kFactor = 0x36fdf0;
constexpr uint32_t kStep = 0x36fdf4;
constexpr uint32_t kSize = 0x36fdf8;
constexpr uint32_t kLimit = 0x36fdbc;
constexpr uint32_t kFocusStep = 0x36fe00;
constexpr uint32_t kAngleStep = 0x36fe6c;
constexpr uint32_t kRootAngle = 0x36fe84;
constexpr uint32_t kRootY = 0x36feb0;
constexpr uint32_t kBlendTable = 0x2bcfc0;

constexpr uint32_t kColourTable = 0x348b20;
constexpr uint32_t kHeaderRatio = 0x36fcd4;
constexpr uint32_t kDateRatio = 0x36fcd8;
constexpr uint32_t kSizeRatio = 0x36fcdc;
constexpr uint32_t kTitleRatios = 0x2bd140;
constexpr uint32_t kCentreScale = 0x36fdac;
constexpr uint32_t kRightScale = 0x36fda4;
constexpr uint32_t kLineScale = 0x36fdb8;
constexpr uint32_t kHintStep = 0x36fcec;
constexpr uint32_t kHintStepPal = 0x36fce8;
constexpr uint32_t kAngleWrap = 0x36fdc0;

constexpr uint32_t kTileTable = 0x00366148;
constexpr uint32_t kGuideX = 0x002bd2e0;
constexpr uint32_t kSaveTitleScale = 0x36fda4;
constexpr uint32_t kSaveLineScale = 0x36fdb4;

constexpr uint32_t kDirections = 0x002BD7B0, kColours = 0x002BD810, kAmbient = 0x002BD870;
constexpr uint32_t kItemAngle = 0x0036FEA4;

Vec4 vector(const ProgramImage& program, uint32_t address) { return {program.single(address), program.single(address + 4), program.single(address + 8), program.single(address + 12)}; }

browser::FlareConstants loadFlare(const ProgramImage& program) {
    browser::FlareConstants c;
    c.step = program.single(kStep);
    c.size = program.single(kSize);
    c.factor = program.single(kFactor);
    c.limit = program.single(kLimit);
    c.focusStep = program.single(kFocusStep);
    c.angleStep = program.single(kAngleStep);
    c.rootAngle = program.single(kRootAngle);
    c.rootY = program.single(kRootY);
    for (uint32_t k = 0; k < 4; ++k) c.blend[k] = program.integer(kBlendTable + 8u * k);
    browser::TransitionConstants& t = c.transition;
    t.leaveScale = program.single(0x36fe34);
    t.slideAngle = program.single(0x36fe3c);
    t.lift = program.single(0x36fe40);
    t.leftTurn = {program.single(0x36fe44), program.single(0x36fe48)};
    t.rightTurn = {program.single(0x36fe4c), program.single(0x36fe50)};
    t.returnRest = {program.single(0x36fe54), program.single(0x36fe58)};
    t.returnSpin = program.single(0x36fe5c);
    t.returnLeftX = program.single(0x36fe60);
    t.returnRight = {program.single(0x36fe64), program.single(0x36fe68)};
    t.entryAngle = program.single(0x36fe84);
    t.entryY = program.single(0x36fe8c);
    t.itemAngle = program.single(0x36fea4);
    return c;
}

browser::DetailConstants loadDetail(const ProgramImage& program, const std::array<float, 8>& titleRatios) {
    browser::DetailConstants c;
    for (uint32_t i = 0; i < 2; ++i)
        for (uint32_t k = 0; k < 3; ++k) c.colours[i][k] = program.integer(kColourTable + 12u * i + 4u * k);
    c.headerRatio = program.single(kHeaderRatio);
    c.dateRatio = program.single(kDateRatio);
    c.sizeRatio = program.single(kSizeRatio);
    c.titleRatios = titleRatios;
    c.centreScale = program.single(kCentreScale);
    c.lineScale = program.single(kLineScale);
    c.rightScale = program.single(kRightScale);
    c.hintStep = program.single(kHintStep);
    c.hintStepPal = program.single(kHintStepPal);
    for (uint32_t i = 0; i < 7; ++i) c.wrap[i] = program.single(kAngleWrap + 4u * i);
    return c;
}

browser::ChromeData loadChrome(const ProgramImage& program, const std::array<float, 8>& titleRatios) {
    browser::ChromeData c;
    for (uint32_t mode = 0; mode < 8; ++mode) {
        const uint32_t at = kBlendTable + 0x30u * mode;
        c.blendRows[mode] = {program.integer(at), program.integer(at + 8), program.integer(at + 0x10), program.integer(at + 0x18), program.integer(at + 0x20)};
    }
    for (uint32_t k = 0; k < 8; ++k) c.tileOffsets[k] = program.integer(kTileTable + 4u * k);
    c.saveTitleRatios = titleRatios;
    c.saveTitleScale = program.single(kSaveTitleScale);
    c.saveLineScale = program.single(kSaveLineScale);
    for (uint32_t row = 0; row < 8; ++row)
        for (uint32_t picture = 0; picture < 4; ++picture) c.guideX[row][picture] = program.integer(kGuideX + 16u * row + 4u * picture);
    return c;
}

browser::IconLightTables loadLights(const ProgramImage& program) {
    browser::IconLightTables out;
    for (uint32_t k = 0; k < 2; ++k) {
        for (uint32_t i = 0; i < 3; ++i) {
            out.directions[k][i] = vector(program, kDirections + 0x30 * k + 0x10 * i);
            out.colours[k][i] = vector(program, kColours + 0x30 * k + 0x10 * i);
        }
        out.ambient[k] = vector(program, kAmbient + 0x10 * k);
    }
    return out;
}

}

browser::BrowserData loadBrowserData(const ProgramImage& program) {
    std::array<float, 8> titleRatios;
    for (uint32_t i = 0; i < 8; ++i) titleRatios[i] = program.single(kTitleRatios + 4u * i);
    browser::BrowserData data;
    data.chrome = loadChrome(program, titleRatios);
    data.detail = loadDetail(program, titleRatios);
    data.flare = loadFlare(program);
    data.lights = loadLights(program);
    data.itemAngle = program.single(kItemAngle);
    return data;
}

}
