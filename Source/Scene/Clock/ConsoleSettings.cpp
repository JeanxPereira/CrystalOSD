#include "Scene/Clock/ConsoleSettings.hpp"

namespace scene {

ConsoleSettings consoleSettingsOf(uint32_t param, uint32_t date) {
    ConsoleSettings s;
    s.spdif = (param & 1) != 0;
    s.aspect = static_cast<int32_t>((param >> 1) & 3);
    s.videoOutput = ((param >> 3) & 1) != 0;
    s.language = static_cast<int32_t>((param >> 4) & 0x1F);
    s.timeZone = static_cast<int32_t>(param << 12) >> 21;
    s.city = static_cast<int32_t>((param >> 20) & 0x1FF);
    s.summerTime = ((param >> 29) & 1) != 0;
    s.timeFormat = static_cast<int32_t>((param >> 30) & 1);
    s.dateFormat = static_cast<int32_t>(date & 3);
    s.item17 = ((date >> 2) & 1) != 0;
    s.item18 = ((date >> 3) & 1) != 0;
    s.remote = ((date >> 4) & 1) != 0;
    return s;
}

}
