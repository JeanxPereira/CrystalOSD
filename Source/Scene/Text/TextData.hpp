#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "Scene/Menus/MenuTypes.hpp"

namespace scene {

using TextColour = std::array<int32_t, 3>;

struct PalScale {
    double multiply = 0, divide = 1;
};

struct IconRecord {
    std::array<int32_t, 4> colour{};
    int32_t z = 0, blend = 0, textured = 0;
};

struct TextData {
    static constexpr size_t kLanguages = 8, kStrings = 527, kEscapeColours = 10, kPanels = 8, kPictures = 7;

    std::array<std::array<std::string, kStrings>, kLanguages> languages;
    std::array<TextColour, kEscapeColours> escapeColours{};

    std::array<std::string, 3> dateNone;
    std::string dateYearFirst, dateYearLast;
    std::array<std::string, 2> timeNone;
    std::string time24, time12, morning, afternoon, summerMark, noMark, timeLine;
    std::string arrow, leftArrow, rightArrow;
    std::string formatYear, format02, format2, fixedOpen, fixedClose, slash, space, colon;
    std::string valueTemplate12, valueTemplate24, fieldMorning, fieldAfternoon;

    float dateRatio = 0, hintRatio = 0, versionRatio = 0, optionsDivisor = 0, palTvRatio = 0;
    PalScale palY, hintPalY, iconPalY;
    std::array<double, 3> versionPal{};
    double listPalChosen = 0, listPalValue = 0;

    IconRecord iconRecord;
    std::array<std::array<int32_t, 4>, kPictures> iconPlaces{};
    std::array<std::array<std::array<int32_t, 4>, kPanels>, 2> panels{};
    std::array<std::array<int32_t, 4>, kLanguages> slotX{};
    std::array<int32_t, 4> slotPictures{};

    TextColour hintColour{}, chosenColour{}, plainColour{}, valueColour{}, titleColour{};
    std::array<AdjustField, 3> adjustTemplate{};
    std::vector<int32_t> zoneNames, zoneAltNames;
};

}
