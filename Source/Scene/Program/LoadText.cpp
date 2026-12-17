#include "Scene/Program/Loaders.hpp"

namespace scene {

namespace {

constexpr uint32_t kLanguageTables = 0x002ad200;
constexpr uint32_t kEscapeColours = 0x00348b20;
constexpr uint32_t kDateNone[3] = {0x00360d00, 0x00360d38, 0x00360d38};  // aP0P00P0P00P0P0, _0: a negative year
constexpr uint32_t kDateYearFirst = 0x00360d28;                  // "%04d/%02d/%02d"
constexpr uint32_t kDateYearLast = 0x00360d60;                   // "%02d/%02d/%04d"
constexpr uint32_t kTimeNone[2] = {0x00360d70, 0x00360db0};      // aP0P00P0P00P0P0_1, _2: a negative hour
constexpr uint32_t kTime24 = 0x00360d98;                         // "\ap@0%2d\ap00:%02d:%02d"
constexpr uint32_t kTime12 = 0x00360df0;                         // the same and " %s"
constexpr uint32_t kMorning = 0x00360e10, kAfternoon = 0x00360e28;  // "\ar0.80\ap@AA\ap00M\ar0.00", the same with P
constexpr uint32_t kSummerMark = 0x00365558, kNoMark = 0x00370138;  // "\ar0.88\ao020\ar0.00", ""
constexpr uint32_t kTimeLine = 0x00370130;                       // "%s %s"
constexpr uint32_t kDateRatio = 0x0036fb94, kHintRatio = 0x0036fb98, kVersionRatio = 0x0036fbb0;
constexpr uint32_t kVersionPal = 0x003656c8;
constexpr uint32_t kPalMultiply = 0x00365570, kPalDivide = 0x00365578;          // func_00226300
constexpr uint32_t kHintPalMultiply = 0x00365590, kHintPalDivide = 0x00365598;  // func_00226958
constexpr uint32_t kIconPalMultiply = 0x00365580, kIconPalDivide = 0x00365588;  // DrawIcon
constexpr uint32_t kPanels = 0x002b2318;  // four string ids per panel, 0x14 apart; + 0xA0 by video mode
constexpr uint32_t kSlots = 0x002b2470;                          // the four slots' x, 16 bytes per language
constexpr uint32_t kSlotPictures = 0x002b24f0;                   // the picture of each slot
constexpr uint32_t kHintColour = 0x002b2460;
constexpr uint32_t kIconRecord = 0x002b2260;                     // DrawIcon's rectangle record
constexpr uint32_t kIconPlaces = 0x002b22a0;                     // u0, v0, u1, v1 per picture
constexpr uint32_t kChosenColour = 0x002b2540, kPlainColour = 0x002b2550, kValueColour = 0x002b2560, kTitleColour = 0x002b2570;
constexpr uint32_t kArrow = 0x003702c0;                          // "o018"
constexpr uint32_t kLeftArrow = 0x003701e8, kRightArrow = 0x003701f0;  // the arrows of a value line
constexpr uint32_t kOptionsDivisor = 0x0036fbb4, kZoneTable = 0x002ad988, kZoneCount = 0x002ae5a0;
constexpr uint32_t kZoneEntry = 24, kZoneName = 4, kZoneAltName = 0xC;
constexpr uint32_t kPalTvRatio = 0x0036fb9c;
constexpr uint32_t kAdjustTemplate = 0x003655b0;                 // year, month, day: item, lowest, highest (func_00226E68)
constexpr uint32_t kFormatYear = 0x00370160, kFormat02 = 0x00370168, kFormat2 = 0x00370170;  // "%04d", "%02d", "%2d"
constexpr uint32_t kFixedOpen = 0x00370178, kFixedClose = 0x00370180;                        // "p@0", "p00"
constexpr uint32_t kSlash = 0x00370188, kSpace = 0x00370190, kColon = 0x00370198;
constexpr uint32_t kValueTemplate12 = 0x003655d8, kValueTemplate24 = 0x00365600;
constexpr uint32_t kFieldMorning = 0x00365618, kFieldAfternoon = 0x00365630;
constexpr uint32_t kListPalChosen = 0x00365950, kListPalValue = 0x00365958;

TextColour colourOf(const ProgramImage& p, uint32_t at) { return {p.integer(at), p.integer(at + 4), p.integer(at + 8)}; }

PalScale scaleOf(const ProgramImage& p, uint32_t multiply, uint32_t divide) { return {p.doubleAt(multiply), p.doubleAt(divide)}; }

}

TextData loadTextData(const ProgramImage& p) {
    TextData d;
    for (uint32_t language = 0; language < TextData::kLanguages; ++language) {
        const uint32_t strings = p.word(kLanguageTables + 4 * language);
        for (uint32_t id = 0; id < TextData::kStrings; ++id) d.languages[language][id] = p.string(p.word(strings + 4 * id));
    }
    for (uint32_t n = 0; n < TextData::kEscapeColours; ++n) d.escapeColours[n] = colourOf(p, kEscapeColours + 12 * n);

    for (size_t i = 0; i < 3; ++i) d.dateNone[i] = p.string(kDateNone[i]);
    d.dateYearFirst = p.string(kDateYearFirst);
    d.dateYearLast = p.string(kDateYearLast);
    for (size_t i = 0; i < 2; ++i) d.timeNone[i] = p.string(kTimeNone[i]);
    d.time24 = p.string(kTime24);
    d.time12 = p.string(kTime12);
    d.morning = p.string(kMorning);
    d.afternoon = p.string(kAfternoon);
    d.summerMark = p.string(kSummerMark);
    d.noMark = p.string(kNoMark);
    d.timeLine = p.string(kTimeLine);
    d.arrow = p.string(kArrow);
    d.leftArrow = p.string(kLeftArrow);
    d.rightArrow = p.string(kRightArrow);
    d.formatYear = p.string(kFormatYear);
    d.format02 = p.string(kFormat02);
    d.format2 = p.string(kFormat2);
    d.fixedOpen = p.string(kFixedOpen);
    d.fixedClose = p.string(kFixedClose);
    d.slash = p.string(kSlash);
    d.space = p.string(kSpace);
    d.colon = p.string(kColon);
    d.valueTemplate12 = p.string(kValueTemplate12);
    d.valueTemplate24 = p.string(kValueTemplate24);
    d.fieldMorning = p.string(kFieldMorning);
    d.fieldAfternoon = p.string(kFieldAfternoon);

    d.dateRatio = p.single(kDateRatio);
    d.hintRatio = p.single(kHintRatio);
    d.versionRatio = p.single(kVersionRatio);
    d.optionsDivisor = p.single(kOptionsDivisor);
    d.palTvRatio = p.single(kPalTvRatio);
    d.palY = scaleOf(p, kPalMultiply, kPalDivide);
    d.hintPalY = scaleOf(p, kHintPalMultiply, kHintPalDivide);
    d.iconPalY = scaleOf(p, kIconPalMultiply, kIconPalDivide);
    for (uint32_t i = 0; i < 3; ++i) d.versionPal[i] = p.doubleAt(kVersionPal + 8 * i);
    d.listPalChosen = p.doubleAt(kListPalChosen);
    d.listPalValue = p.doubleAt(kListPalValue);

    for (uint32_t i = 0; i < 4; ++i) d.iconRecord.colour[i] = p.integer(kIconRecord + 4 * i);
    d.iconRecord.z = p.integer(kIconRecord + 0x30);
    d.iconRecord.blend = p.integer(kIconRecord + 0x34);
    d.iconRecord.textured = p.integer(kIconRecord + 0x38);
    for (uint32_t n = 0; n < TextData::kPictures; ++n)
        for (uint32_t i = 0; i < 4; ++i) d.iconPlaces[n][i] = p.integer(kIconPlaces + 16 * n + 4 * i);
    for (uint32_t video = 0; video < 2; ++video)
        for (uint32_t panel = 0; panel < TextData::kPanels; ++panel)
            for (uint32_t slot = 0; slot < 4; ++slot) d.panels[video][panel][slot] = p.integer(kPanels + 0x14 * panel + (video != 0 ? 0xa0u : 0u) + 4 * slot);
    for (uint32_t language = 0; language < TextData::kLanguages; ++language)
        for (uint32_t slot = 0; slot < 4; ++slot) d.slotX[language][slot] = p.integer(kSlots + 16 * language + 4 * slot);
    for (uint32_t slot = 0; slot < 4; ++slot) d.slotPictures[slot] = p.integer(kSlotPictures + 4 * slot);

    d.hintColour = colourOf(p, kHintColour);
    d.chosenColour = colourOf(p, kChosenColour);
    d.plainColour = colourOf(p, kPlainColour);
    d.valueColour = colourOf(p, kValueColour);
    d.titleColour = colourOf(p, kTitleColour);
    for (uint32_t n = 0; n < 3; ++n) d.adjustTemplate[n] = {p.integer(kAdjustTemplate + 12 * n), p.integer(kAdjustTemplate + 12 * n + 4), p.integer(kAdjustTemplate + 12 * n + 8)};
    const int32_t zones = p.integer(kZoneCount);
    for (int32_t i = 0; i < zones; ++i) {
        d.zoneNames.push_back(p.integer(kZoneTable + kZoneEntry * static_cast<uint32_t>(i) + kZoneName));
        d.zoneAltNames.push_back(p.integer(kZoneTable + kZoneEntry * static_cast<uint32_t>(i) + kZoneAltName));
    }
    return d;
}

}
