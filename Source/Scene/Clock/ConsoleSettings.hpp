#pragma once
#include <cstdint>

namespace scene {

struct ConsoleSettings {
    bool spdif = false;
    int32_t aspect = 0;
    bool videoOutput = false;
    int32_t language = 0;
    int32_t timeZone = 0;
    int32_t city = 0;
    bool summerTime = false;
    int32_t timeFormat = 0;
    int32_t dateFormat = 0;
    bool item17 = false;
    bool item18 = false;
    bool remote = false;

    bool operator==(const ConsoleSettings&) const = default;

    int32_t aspectChoice() const { return aspect < 3 ? aspect : 0; }
    int32_t dateFormatChoice() const { return dateFormat < 3 ? dateFormat : 0; }
};

ConsoleSettings consoleSettingsOf(uint32_t param, uint32_t date);

}
