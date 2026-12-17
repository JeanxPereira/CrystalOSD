#include "Scene/Cold/ColdConfig.hpp"

#include <algorithm>

#include "Scene/Math/Numeric.hpp"
#include "Scene/Clock/ClockState.hpp"

namespace scene {

namespace {

constexpr int32_t kBaseCity = 0x33;
constexpr int32_t kCityLimit = 0x80;
constexpr int32_t kLanguageDefault = 1;

int32_t languageOf(uint32_t& param, int videoMode) {
    const uint32_t field = (param >> 4) & 0x1F;
    if (videoMode == 0) return field == 1 ? 1 : 0;
    if (field == 0) {
        param = (param & ~0x1F0u) | (static_cast<uint32_t>(kLanguageDefault) << 4);
        return kLanguageDefault;
    }
    return field < 8 ? static_cast<int32_t>(field) : kLanguageDefault;
}

}

ColdSettingsWords coldSettingsWords(const MenuData& data, const ColdInputs& inputs) {
    ColdSettingsWords w;
    const uint32_t kept = data.settingsParam & 0x80000000u;
    w.param = kept | (static_cast<uint32_t>(inputs.aspect) & 3u) << 1 | (static_cast<uint32_t>(inputs.language) & 0x1Fu) << 4 |
              (static_cast<uint32_t>(inputs.timeZone) & 0x7FFu) << 9 | (static_cast<uint32_t>(inputs.city) & 0x1FFu) << 20 |
              (inputs.summerTime ? 1u : 0u) << 29 | (static_cast<uint32_t>(inputs.timeFormat) & 1u) << 30;
    w.date = (data.settingsDate & ~3u) | (static_cast<uint32_t>(inputs.dateFormat) & 3u);
    w.keyboard = 0;
    return w;
}

OptionsDialog coldOptions(const MenuData& data) {
    OptionsDialog out;
    for (size_t n = 0; n < data.optionPages.size(); ++n) {
        const OptionsPageData& d = data.optionPages[n];
        OptionsPage& p = out.pages[n];
        p.page.word0 = d.page.word0;
        p.page.count = d.page.count;
        p.page.titleWidth = d.page.titleWidth;
        p.page.selected = d.page.selected;
        p.page.word14 = d.page.word14;
        p.page.level = d.page.level;
        p.page.word2c = d.page.word2c;
        p.page.word30 = d.page.word30;
        p.page.glow = d.page.glow;
        p.offset = d.offset;
        p.hints = d.hints;
        p.rows = d.rows;
        p.words = d.words;
    }
    out.cities = data.cities;
    for (size_t i = 0; i < out.items.size(); ++i) out.items[i] = data.items[20 + i];
    return out;
}

ColdConfigOut coldConfig(const MenuData& data, const ColdSettingsWords& words, int videoMode, const ColdLengths& lengths, const ColdTimeOut& time, int selected) {
    ColdConfigOut out;
    uint32_t param = words.param;
    ConfigItems& items = out.items;
    for (size_t i = 0; i < items.size(); ++i) items[i] = data.items[i];
    const uint32_t aspect = (param >> 1) & 3;
    items[0] = aspect < 3 ? static_cast<int32_t>(aspect) : 0;
    items[1] = static_cast<int32_t>(param & 1);
    items[2] = static_cast<int32_t>((param >> 3) & 1);
    items[3] = languageOf(param, videoMode);
    items[4] = static_cast<int32_t>(words.keyboard & 1);
    items[13] = static_cast<int32_t>((param >> 30) & 1);
    const uint32_t dateFormat = words.date & 3;
    items[14] = dateFormat < 3 ? static_cast<int32_t>(dateFormat) : 0;
    const int32_t city = static_cast<int32_t>((param >> 20) & 0x1FF);
    items[15] = std::min(city, kCityLimit);
    items[16] = static_cast<int32_t>((param >> 29) & 1);
    items[17] = static_cast<int32_t>((words.date >> 2) & 1);
    items[18] = static_cast<int32_t>((words.date >> 3) & 1);
    items[19] = static_cast<int32_t>((words.date >> 4) & 1);
    const float seconds = ClockLogic::seconds(time.time);
    const float minutes = static_cast<float>(time.time.minutes) + seconds / 60.0f;
    items[6] = time.year;
    items[7] = time.month;
    items[8] = time.day;
    items[9] = toInt(ClockLogic::hours(time.time));
    items[10] = toInt(minutes);
    items[11] = toInt(seconds);
    out.param = param;

    out.entries = data.entries;
    out.page.word0 = data.page.word0;
    out.page.firstEntry = data.page.firstEntry;
    out.page.count = data.page.count;
    out.page.titleWidth = data.page.titleWidth;
    out.page.selected = selected;
    out.page.word14 = data.page.word14;
    out.page.level = data.page.level;
    out.page.ramp = lengths.config;
    out.page.word2c = data.page.word2c;
    out.page.word30 = data.page.word30;
    out.page.glow = data.page.glow;
    out.menu.word0 = data.menu.word0;
    out.menu.count = data.menu.count;
    out.menu.word0c = data.menu.word0c;
    out.menu.selected = data.menu.selected;
    out.menu.word14 = data.menu.word14;
    out.menu.ramp = lengths.mainMenu;
    out.pages = data.pageWords;
    out.pages[0] = kPageBufferInUse;

    const int32_t keptId = out.entries[static_cast<size_t>(out.page.selected)].id;
    size_t k = 4;
    if (items[19] != 0) {
        out.entries[4] = data.templateFour;
        k = 5;
    }
    out.entries[k] = data.templateVideo;
    out.entries[k].valueCount = data.videoValues[static_cast<size_t>(videoMode)].count;
    out.entries[k].tableId = data.videoValues[static_cast<size_t>(videoMode)].tableId;
    out.entries[k + 1] = data.templateMiddle;
    out.entries[k + 2] = data.templateLast;
    out.entries[k + 2].valueCount = data.lastValues[static_cast<size_t>(videoMode)].count;
    out.entries[k + 2].tableId = data.lastValues[static_cast<size_t>(videoMode)].tableId;
    out.page.count = static_cast<int32_t>(k + 3);
    if (out.entries[static_cast<size_t>(out.page.selected)].id != keptId) {
        int32_t found = 0;
        for (size_t i = 0; i < k + 3; ++i)
            if (out.entries[i].id == keptId) { found = static_cast<int32_t>(i); break; }
        out.page.selected = found;
    }
    return out;
}

ColdConfigOut coldConfig(const MenuData& data, const ColdInputs& inputs, const ColdLengths& lengths, const ColdTimeOut& time) {
    return coldConfig(data, coldSettingsWords(data, inputs), inputs.pal ? 2 : 1, lengths, time, 0);
}


}
