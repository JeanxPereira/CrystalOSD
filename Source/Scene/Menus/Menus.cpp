#include "Scene/Menus/Menus.hpp"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

#include "Scene/Clock/ClockDate.hpp"

namespace scene {

namespace {

constexpr int32_t kStep = 3000;
constexpr uint32_t kAspectConfirm = 0x00227d30, kAdjustEnter = 0x00226fd0, kAdjustConfirm = 0x00227b90, kAdjustCancel = 0x00227be8;
constexpr uint32_t kValueList = 0x00228660;
constexpr uint32_t kEditor = 0x00227ad0, kAdjustString = 0x00227420, kItemString = 0x00228470, kConfigEntries = 0x002b2bf0;

enum class Slot { Enter, Confirm, Cancel };

constexpr uint16_t kMenuSound = 0x6300;
constexpr SoundCommand kLeaveSound{0x6150, 2, 0, 0};

void send(std::vector<SoundCommand>* sounds, uint16_t a2, uint16_t a3 = kPlaceholderA3, bool carriedA3 = false) {
    if (sounds) sounds->push_back({kMenuSound, 1, a2, a3, false, carriedA3});
}

void spritesHide(MenuWorld& w) {
    Ramp& r = w.spriteFade;
    if (r.state == 2) Menus::hide(r);
    else if (r.state == 1) r.state = 3;
}
void spritesShow(MenuWorld& w) {
    Ramp& r = w.spriteFade;
    if (r.state == 0) Menus::show(r);
    else if (r.state == 3) r.state = 1;
}

void appearance(MenuWorld& w, bool up) {
    Ramp& ramp = w.clock.appearance;
    if (ramp.state != (up ? 0 : 2)) return;
    if (up) {
        ramp.counter = 0;
        ramp.changed = 0;
        ramp.state = 0;
        Menus::show(ramp);
    } else Menus::hide(ramp);
    auto& state = w.clock.state;
    for (int32_t i = 0; i < 12; ++i) state.rods[static_cast<size_t>((i + state.currentRod) % 12)].appearance = 0;
}

int32_t aspectOf(const MenuExternals& ext) {
    if (!ext.mechaconParam) throw std::runtime_error("mechaconParam is not in the inputs");
    const int32_t ratio = static_cast<int32_t>((ext.mechaconParam->at(0) >> 1) & 3);
    return ratio < 3 ? ratio : 0;
}

void reloadItem0(MenuWorld& w, const MenuExternals& ext) {
    if (w.menus.configGate && ext.mechaconParam && *w.menus.configGate == 1) w.items[0] = aspectOf(ext);
}

bool dirty(const MenuExternals& ext) {
    if (!ext.configDirty) throw std::runtime_error("configDirty is not in the inputs");
    const auto& d = *ext.configDirty;
    return d[0] != 0 || d[1] != 0 || d[2] != 0;
}

void setGate(MenuWorld& w, int32_t value) {
    if (w.menus.configGate) w.menus.configGate = value;
}

ConfigEntry& entryOf(MenuWorld& w) {
    const int64_t index = (int64_t(w.menus.page.entries) - kConfigEntries) / 0x38 + w.menus.page.selected;
    if (index < 0 || index > 8) throw std::runtime_error("the selected entry is outside the list");
    return w.menus.entries[static_cast<size_t>(index)];
}

void timeFromItems(MenuWorld& w) {
    w.clock.time.milliseconds = 0;
    w.clock.time.seconds = w.items[0xb];
    w.clock.time.minutes = w.items[0xa];
    w.clock.time.hours = w.items[9];
    w.clock.timeFilled = 0;
}

void timeFromClock(MenuWorld& w, const MenuExternals& ext, std::vector<std::string>& notes) {
    if (!ext.rtcMirror || !ext.mechaconParam) {
        notes.push_back("the console clock is not in the capture: the time after a cancel is not modelled");
        return;
    }
    const DateWords moved = localOf(*ext.rtcMirror, zoneOf(ext.mechaconParam->at(0)));
    w.clock.time.milliseconds = 0;
    w.clock.time.seconds = moved[5];
    w.clock.time.minutes = moved[4];
    w.clock.time.hours = moved[3];
    w.clock.timeFilled = 0;
}

void orderFields(MenuWorld& w, const MenuExternals& ext) {
    if (!ext.mechaconParam) return;
    struct Field {
        int32_t item, low, high;
    };
    static constexpr Field year{6, 2000, 2099}, month{7, 1, 12}, day{8, 1, 31};
    const uint32_t format = ext.mechaconParam->at(1) & 3;
    const Field* order[3];
    if (format == 1) { order[0] = &month; order[1] = &day; order[2] = &year; }
    else if (format == 2) { order[0] = &day; order[1] = &month; order[2] = &year; }
    else if (format == 0) { order[0] = &year; order[1] = &month; order[2] = &day; }
    else return;
    for (size_t k = 0; k < 3; ++k) w.menus.adjustFields[k] = {order[k]->item, order[k]->low, order[k]->high};
}

void checkDate(MenuWorld& w, const MenuExternals& ext, const ConfigEntry& entry) {
    if (!ext.mechaconParam) return;
    const std::array<int32_t, 6> now{w.items[6], w.items[7], w.items[8], w.items[9], w.items[10], w.items[11]};
    const DateCheck check = dateCheck(now, ext.mechaconParam->at(0));
    for (size_t i = 0; i < 6; ++i) w.items[6 + i] = check.items[i];
    for (int32_t k = 0; k < entry.valueCount; ++k) {
        AdjustField& field = w.menus.adjustFields.at(static_cast<size_t>(k));
        if (field.item < 6 || field.item > 11) continue;
        field.lowest = check.ranges[static_cast<size_t>(field.item - 6)][0];
        field.highest = check.ranges[static_cast<size_t>(field.item - 6)][1];
    }
}

void adjustmentOpens(MenuWorld& w, const MenuExternals& ext, const ConfigEntry& entry) {
    orderFields(w, ext);
    w.clock.scaleTarget = 0;
    spritesHide(w);
    w.items[0xb] = 0;
    timeFromItems(w);
    checkDate(w, ext, entry);
}

void callback(MenuWorld& w, MenuExternals& ext, Slot slot, std::vector<std::string>& notes) {
    ConfigEntry& entry = entryOf(w);
    const uint32_t address = slot == Slot::Enter ? entry.enter : slot == Slot::Confirm ? entry.confirm : entry.cancel;
    switch (address) {
    case kAspectConfirm:
        if (ext.configDirty && w.items[0] != aspectOf(ext)) (*ext.configDirty)[0] = 1;
        break;
    case kAdjustEnter: adjustmentOpens(w, ext, entry); break;
    case kAdjustConfirm:
        if (w.rtcWrite && ext.mechaconParam)
            *w.rtcWrite = rtcOf({w.items[6], w.items[7], w.items[8], w.items[9], w.items[10], w.items[11]}, zoneOf(ext.mechaconParam->at(0)));
        w.clock.scaleTarget = 1;
        spritesShow(w);
        break;
    case kAdjustCancel:
        timeFromClock(w, ext, notes);
        w.clock.scaleTarget = 1;
        spritesShow(w);
        break;
    default: break;
    }
}

void adjustmentFrame(MenuWorld& w, const MenuExternals& ext) {
    ConfigEntry& entry = entryOf(w);
    if (entry.frameCallback == kValueList) {
        if (w.clock.menuRamp.state == 0) {
            if (ext.pad.pressed & pad::Left) send(w.sounds, 6, 0xFFFF);
            if (ext.pad.pressed & pad::Right) send(w.sounds, 6, 0xFFFF);
        }
        return;
    }
    if (entry.frameCallback != kEditor) return;
    if (w.clock.menuRamp.state == 0) {
        const uint32_t pressed = ext.pad.pressed, repeat = ext.pad.repeating;
        const int32_t count = entry.valueCount;
        int32_t cursor = entry.valueIndex;
        if (pressed & pad::Left) {
            send(w.sounds, 6);
            cursor -= 1;
            if (cursor < 0) cursor += count;
        }
        if (pressed & pad::Right) {
            send(w.sounds, 6);
            cursor += 1;
            if (cursor == count) cursor = 0;
        }
        entry.valueIndex = cursor;
        const AdjustField field = w.menus.adjustFields.at(static_cast<size_t>(cursor));
        int32_t& value = w.items.at(static_cast<size_t>(field.item));
        if (repeat & pad::Up) {
            send(w.sounds, 6);
            const int32_t next = value + 1;
            value = next > field.highest ? field.lowest : next;
            checkDate(w, ext, entry);
        }
        if (repeat & pad::Down) {
            if (!(repeat & pad::Up)) send(w.sounds, 6);
            const int32_t next = value - 1;
            value = next < field.lowest ? field.highest : next;
            checkDate(w, ext, entry);
        }
    }
    timeFromItems(w);
}

void valueIndex(ConfigEntry& entry, int32_t item) {
    constexpr int32_t values[3] = {0, 1, 2};
    const int32_t count = entry.valueCount;
    if (count <= 0 || (entry.valueIndex >= 0 && entry.valueIndex < 3 && item == values[entry.valueIndex])) return;
    entry.valueIndex = 0;
    for (int32_t n = 0; n < count; ++n)
        if (item == values[n]) {
            entry.valueIndex = n;
            return;
        }
}

void stringCallback(MenuWorld& w, const MenuExternals& ext) {
    ConfigEntry& entry = entryOf(w);
    if (entry.stringCallback == kAdjustString) orderFields(w, ext);
    else if (entry.stringCallback == kItemString && entry.item == 0) valueIndex(entry, w.items[0]);
}

void listMove(MenuWorld& w, int32_t direction) {
    CubeList& list = w.cubes.list;
    const bool pal = w.menus.videoMode == 2;
    const int32_t rate = pal ? 50 : static_cast<int32_t>(w.menus.listConstants.rate);
    const int32_t half = (rate + static_cast<int32_t>(static_cast<uint32_t>(rate) >> 31)) >> 1;
    if (half == 0) throw std::runtime_error("the list's rate is zero");
    const int32_t left = list.left + direction * kStep;
    list.left = left;
    const int32_t speed = static_cast<int32_t>((int64_t(std::abs(left)) * 2) / half);
    list.speed = speed;
    list.slowing = speed / half;
}

int32_t clampTo(int32_t x, int32_t tail) { return x < 0 ? 0 : std::min(x, tail); }

int32_t listAlpha(MenuWorld& w) {
    const int32_t tail = w.clock.tail;
    if (tail == 0) throw std::runtime_error("the tail length is zero");
    const int32_t a = (clampTo(w.menus.page.ramp.counter - (w.menus.body + w.menus.menuLengths[0]), tail) << 7) / tail;
    return static_cast<int32_t>((int64_t(a) * clampTo(tail - w.clock.menuRamp.counter, tail)) / tail);
}

int32_t menuAlpha(MenuWorld& w) {
    const int32_t tail = w.clock.tail;
    if (tail == 0) throw std::runtime_error("the tail length is zero");
    return (clampTo(w.clock.menuRamp.counter - w.menus.body, tail) << 7) / tail;
}

void cubesUp(MenuWorld& w) { Menus::show(w.cubes.ramp); }

void crossfadeStart(ListFade& fade, int32_t selected) {
    fade.secondIndex = selected;
    fade.second = fade.first;
    fade.first = 0;
}

constexpr int32_t kRemoteItem = 0x13, kOptionsPeriod = 31400, kGlowStep = 310;
constexpr uint32_t kItemChange = 0x0022cc58, kZoneChange = 0x0022ccc0, kZoneOpen = 0x0022ca80, kZoneHook = 0x0022cdb0;
constexpr int32_t kTimeFormat = 13, kDateFormat = 14, kCity = 15, kSummerTime = 16, kCityLimit = 0x80;

int32_t& optionItem(MenuWorld& w, int32_t n) {
    if (n < 0 || n > 29) throw std::runtime_error("the option's item is outside 0..29");
    return n < 20 ? w.items[static_cast<size_t>(n)] : w.menus.options.items[static_cast<size_t>(n - 20)];
}

int32_t scaleOf(const Ramp& ramp, int32_t scale) {
    if (ramp.length == 0) throw std::runtime_error("a ramp of length 0 divides");
    return ramp.counter * scale / ramp.length;
}

// HDD OSD 0x22BB50: the row's index from the item; the first value whose word is the item, 0 when none is.
void indexFromItem(MenuWorld& w, OptionsPage& page, size_t r) {
    ConfigEntry& row = page.rows[r];
    const std::vector<int32_t>& words = page.words[r];
    if (row.valueCount <= 0) return;
    const int32_t item = optionItem(w, row.item);
    if (item == words.at(static_cast<size_t>(row.valueIndex))) return;
    row.valueIndex = 0;
    if (item == words[0]) return;
    for (int32_t v = 1; v < row.valueCount; ++v)
        if (item == words[static_cast<size_t>(v)]) {
            row.valueIndex = v;
            return;
        }
}

// HDD OSD 0x22CA80: the city list, one value for each city, the row's index the one whose word is the item (the last when none is).
void zoneOpens(MenuWorld& w, OptionsPage& page, size_t r) {
    ConfigEntry& row = page.rows[r];
    const int32_t count = w.menus.options.cities;
    row.valueCount = count;
    page.words[r].resize(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) page.words[r][static_cast<size_t>(i)] = i;
    const int32_t item = optionItem(w, row.item);
    row.valueIndex = count - 1;
    for (int32_t v = 0; v < count; ++v)
        if (item == page.words[r][static_cast<size_t>(v)]) {
            row.valueIndex = v;
            break;
        }
}

// HDD OSD 0x234F78 config_load_clock_osd, items 13 to 16.
void settingsLoaded(MenuWorld& w, const MenuExternals& ext) {
    if (!ext.mechaconParam) return;
    const uint32_t param = ext.mechaconParam->at(0), date = ext.mechaconParam->at(1) & 3;
    w.items[kTimeFormat] = static_cast<int32_t>((param >> 30) & 1);
    w.items[kDateFormat] = date < 3 ? static_cast<int32_t>(date) : 0;
    w.items[kCity] = std::min(static_cast<int32_t>((param >> 20) & 0x1FF), kCityLimit);
    w.items[kSummerTime] = static_cast<int32_t>((param >> 29) & 1);
}

// The inverse for the three the host keeps: time format bit 30 and summer time bit 29 of the settings word, date format the low two bits of the date word.
void settingsSaved(MenuWorld& w, MenuExternals& ext) {
    if (!ext.mechaconParam) return;
    uint32_t& param = ext.mechaconParam->at(0);
    uint32_t& date = ext.mechaconParam->at(1);
    param = (param & ~0x60000000u) | (static_cast<uint32_t>(w.items[kTimeFormat] & 1) << 30) | (static_cast<uint32_t>(w.items[kSummerTime] & 1) << 29);
    date = (date & ~3u) | static_cast<uint32_t>(w.items[kDateFormat] & 3);
}

void optionsPush(MenuWorld& w, std::vector<std::string>& notes) {
    OptionsDialog& o = w.menus.options;
    ConfigPage& list = w.menus.page;
    const int32_t mouse = w.items[kRemoteItem] != 0 ? 6 : 5;
    int32_t which = -1;
    if (list.selected == 0) which = kOptionsClock;
    else if (list.selected == mouse) which = kOptionsMouse;
    else if (list.selected == mouse + 1) which = kOptionsKeyboard;
    if (which < 0) return;
    if (o.pages[static_cast<size_t>(which)].rows.empty()) {
        notes.push_back("the Options pages are not in the inputs");
        return;
    }
    send(w.sounds, 4);
    Menus::hide(list.ramp);
    // HDD OSD 0x22D558
    Ramp& dialog = w.menus.dialogRamp;
    dialog.length = w.clock.tail + w.menus.body;
    Menus::show(dialog);
    o.pushed = which;
    o.pages[static_cast<size_t>(which)].page.ramp.length = w.clock.tail;
}

// HDD OSD 0x22ABC8
void optionsOpen(MenuWorld& w) {
    OptionsDialog& o = w.menus.options;
    o.current = o.pushed;
    OptionsPage& p = o.pages[static_cast<size_t>(o.current)];
    const int32_t fps = w.menus.videoMode == 2 ? 50 : 60;
    o.fading = {16 * fps / 60, 0, 0, 0};
    o.fresh = {16 * fps / 60, 0, 0, 0};
    o.leftRow = p.page.selected;
    Menus::show(o.fresh);
    p.page.glow = 0;
    for (size_t r = 0; r < p.rows.size(); ++r) {
        if (p.rows[r].rest[0] == kZoneOpen) zoneOpens(w, p, r);
        else indexFromItem(w, p, r);
    }
    Menus::show(p.page.ramp);
}

// HDD OSD 0x22D5A0, 0x230F48
void optionsClose(MenuWorld& w) {
    Menus::hide(w.menus.dialogRamp);
    ConfigPage& list = w.menus.page;
    list.ramp.length = w.menus.menuLengths[0] + w.menus.body + w.clock.tail;
    list.ramp.counter = w.menus.menuLengths[0] - 1;
    list.ramp.state = 1;
    list.glow = 0;
    send(w.sounds, 0xA);
}

// HDD OSD 0x22B8E8: the row the page moves to; the row it leaves fades out on the ramp the new row was fading in on.
void optionsMove(MenuWorld& w, OptionsPage& p, int32_t to) {
    OptionsDialog& o = w.menus.options;
    ConfigPage& page = p.page;
    if (to == page.selected) return;
    o.fading = o.fresh;
    o.fading.state = 3;
    o.leftRow = page.selected;
    o.fresh = {o.fresh.length, 0, 0, 0};
    Menus::show(o.fresh);
    page.selected = to < page.count ? std::max(to, 0) : page.count - 1;
    send(w.sounds, 5);
}

void rowChanged(MenuWorld& w, OptionsPage& p, size_t r) {
    ConfigEntry& row = p.rows[r];
    if (row.rest[1] == kItemChange || row.rest[1] == kZoneChange) optionItem(w, row.item) = p.words[r].at(static_cast<size_t>(row.valueIndex));
}

// HDD OSD 0x22B5F8
void optionsList(MenuWorld& w, MenuExternals& ext, OptionsPage& p) {
    ConfigPage& page = p.page;
    if (scaleOf(page.ramp, 128) < 128) return;
    const uint32_t pressed = ext.pad.pressed;
    const bool arrows = page.count >= 2;
    if ((pressed & pad::Up) && arrows) {
        optionsMove(w, p, page.selected - 1 < 0 ? page.count : page.selected - 1);
    } else if ((pressed & pad::Down) && arrows) {
        optionsMove(w, p, page.selected + 1 >= page.count ? 0 : page.selected + 1);
    } else if (pressed & pad::Cross) {
        // HDD OSD 0x22BBD8
        page.glow = 0;
        ConfigEntry& row = p.rows[static_cast<size_t>(page.selected)];
        if (row.rest[0] == kZoneOpen) w.menus.options.toggle = 0;
        setGate(w, 0);
        page.level = 1;
        send(w.sounds, 4);
    } else if (pressed & pad::Circle) {
        if (page.ramp.state == 2) Menus::hide(page.ramp);
    }
}

// HDD OSD 0x22B790
void optionsValue(MenuWorld& w, MenuExternals& ext, OptionsPage& p) {
    ConfigPage& page = p.page;
    const size_t r = static_cast<size_t>(page.selected);
    ConfigEntry& row = p.rows[r];
    uint32_t pressed = ext.pad.pressed;
    if (row.rest[2] == kZoneHook) pressed |= ext.pad.held & (pad::Left | pad::Right);
    pressed &= pad::Left | pad::Right | pad::Cross | pad::Circle;
    if (pressed & pad::Left) {
        const int32_t index = row.valueIndex - 1;
        row.valueIndex = index < 0 ? index + row.valueCount : index;
        rowChanged(w, p, r);
        send(w.sounds, 6);
    } else if (pressed & pad::Right) {
        const int32_t index = row.valueIndex + 1;
        row.valueIndex = index >= row.valueCount ? index - row.valueCount : index;
        rowChanged(w, p, r);
        send(w.sounds, 6);
    } else if (pressed & pad::Cross) {
        // HDD OSD 0x22BC80
        page.glow = 0;
        optionItem(w, row.item) = p.words[r].at(static_cast<size_t>(row.valueIndex));
        if (!ext.configDirty) throw std::runtime_error("configDirty is not in the inputs");
        (*ext.configDirty)[0] = 1;
        settingsSaved(w, ext);
        settingsLoaded(w, ext);
        setGate(w, 1);
        page.level = 2;
        send(w.sounds, 4);
    } else if (pressed & pad::Circle) {
        // HDD OSD 0x22BD60
        page.glow = 0;
        setGate(w, 1);
        settingsLoaded(w, ext);
        indexFromItem(w, p, r);
        page.level = 3;
        send(w.sounds, 0xA);
    }
}

// HDD OSD 0x22B3A8
void optionsTick(MenuWorld& w, MenuExternals& ext) {
    OptionsDialog& o = w.menus.options;
    if (o.current < 0) {
        o.focused = 0;
        return;
    }
    OptionsPage& p = o.pages[static_cast<size_t>(o.current)];
    ConfigPage& page = p.page;
    Ramp& ramp = page.ramp;
    if (ramp.state != 0) o.panelAlpha = scaleOf(ramp, 128);
    tickRamp(o.fading);
    tickRamp(o.fresh);
    tickRamp(ramp);
    const int32_t period = (w.menus.videoMode == 2 ? 50 : 60) * kOptionsPeriod / 60;
    const int32_t glow = page.glow + kGlowStep;
    page.glow = glow >= period ? glow - 2 * period : glow;
    if (ramp.state == 1 || ramp.state == 2) {
        if (scaleOf(ramp, 128) != 0) {
            o.focused = 1;
            o.panelOn = 1;
        }
        if (page.level == 0) optionsList(w, ext, p);
        else if (page.level == 1) optionsValue(w, ext, p);
        else if (page.level == 2) {
            if (!dirty(ext)) page.level = 0;
        } else if (page.level == 3) page.level = 0;
    } else if (ramp.state == 3 && scaleOf(ramp, 128) == 0) {
        if (o.focused != 0) {
            o.focused = 0;
            o.panelOn = 0;
        }
    }
}

// HDD OSD 0x22D5D8
void optionsDialog(MenuWorld& w, MenuExternals& ext, std::vector<std::string>& notes) {
    OptionsDialog& o = w.menus.options;
    Ramp& dialog = w.menus.dialogRamp;
    optionsTick(w, ext);
    tickRamp(dialog);
    if (o.pushed < 0) {
        if (dialog.state != 0) notes.push_back("dialogRamp is not hidden: that page is not modelled");
        return;
    }
    if (dialog.state == 1) {
        if (dialog.counter == w.menus.body) optionsOpen(w);
    } else if (dialog.state == 0) {
        if (o.current == o.pushed) o.current = -1;
    } else if (dialog.state == 2) {
        if (o.current >= 0 && o.pages[static_cast<size_t>(o.current)].page.ramp.state == 3) optionsClose(w);
    }
}

void listInput(MenuWorld& w, MenuExternals& ext, std::vector<std::string>& notes) {
    ConfigPage& page = w.menus.page;
    const uint32_t pressed = ext.pad.pressed;
    const int32_t count = page.count;
    if (pressed & pad::Up) {
        send(w.sounds, 5);
        listMove(w, 1);
        crossfadeStart(w.menus.listFade, page.selected);
        const int32_t selected = page.selected - 1;
        page.selected = selected < 0 ? count - 1 : selected;
    } else if (pressed & pad::Down) {
        send(w.sounds, 5);
        listMove(w, -1);
        crossfadeStart(w.menus.listFade, page.selected);
        const int32_t selected = page.selected + 1;
        page.selected = selected < count ? selected : 0;
    } else if (pressed & pad::Cross) {
        callback(w, ext, Slot::Enter, notes);
        send(w.sounds, 4);
        page.level = 1;
        setGate(w, page.selected == 0 ? -1 : 0);
    } else if (pressed & pad::Square) {
        send(w.sounds, 2, 0x180);
        send(w.sounds, 3, kPlaceholderA3, true);
        Menus::show(w.clock.menuRamp);
    } else if (pressed & pad::Circle) {
        send(w.sounds, 0xA, 0x180);
        Menus::hide(page.ramp);
    } else if (pressed & pad::Triangle) {
        optionsPush(w, notes);
    }
}

void entryInput(MenuWorld& w, MenuExternals& ext, std::vector<std::string>& notes) {
    ConfigPage& page = w.menus.page;
    const uint32_t pressed = ext.pad.pressed;
    if (pressed & pad::Cross) {
        CubeList& list = w.cubes.list;
        list.pulse = w.menus.listConstants.pulse;
        list.pulsed = (list.position + list.left) / kStep;
        callback(w, ext, Slot::Confirm, notes);
        send(w.sounds, 4, 0x57);
        page.glow = 0;
        page.level = dirty(ext) ? 2 : 0;
        setGate(w, 1);
    } else if (pressed & pad::Circle) {
        callback(w, ext, Slot::Cancel, notes);
        send(w.sounds, 0xA, 9);
        page.level = 0;
        setGate(w, 1);
        reloadItem0(w, ext);
        page.glow = 0;
    }
}

void configPage(MenuWorld& w, MenuExternals& ext, std::vector<std::string>& notes) {
    ConfigPage& page = w.menus.page;
    Ramp& ramp = page.ramp;
    tickRamp(ramp);
    const int32_t first = w.menus.menuLengths[0], third = w.menus.menuLengths[2], tail = w.clock.tail, body = w.menus.body;
    if (ramp.state == 1) {
        if (ramp.counter == first) cubesUp(w);
    } else if (ramp.state == 3) {
        if (ramp.length - ramp.counter == tail) Menus::hide(w.cubes.ramp);
        if (w.menus.dialogRamp.state == 0) {
            if (ramp.counter == first + body) Menus::show(w.clock.vignetteRamp);
            else if (ramp.counter == first) Menus::hide(w.head.greyRamp);
            else if (ramp.counter == third) appearance(w, false);
        }
    } else if (ramp.state == 2 && page.level == 2) {
        if (!dirty(ext)) page.level = 0;
    }
    const int32_t n = static_cast<int32_t>((int64_t(w.menus.videoMode == 2 ? 50 : 60) * 0x7aa8) / 60);
    const int32_t glow = page.glow + 0x136;
    page.glow = glow < n ? glow : glow - 2 * n;

    ListFade& fade = w.menus.listFade;
    fade.first = std::clamp(fade.first + 8, 0, 128);
    fade.second = std::clamp(fade.second - 8, 0, 128);

    if (ramp.state != 0 && w.clock.menuRamp.state != 2) {
        if (page.level == 1) adjustmentFrame(w, ext);
        else stringCallback(w, ext);
    }

    int32_t& active = w.menus.entryActive;
    if (ramp.state == 1) {
        if (listAlpha(w) != 0 && active == 0) active = 1;
    } else if (ramp.state == 3) {
        if (listAlpha(w) == 0 && active != 0) active = 0;
    } else if (ramp.state == 2) {
        const Ramp& menu = w.clock.menuRamp;
        if (menu.state == 1) {
            if (menuAlpha(w) != 0 && active != 0) active = 0;
        } else if (menu.state == 3) {
            if (menuAlpha(w) == 0 && active == 0) active = 1;
        }
        if (menu.state == 0) {
            if (page.level == 0) listInput(w, ext, notes);
            else if (page.level == 1) entryInput(w, ext, notes);
        }
    }
}

constexpr int32_t kVersionJob = 0x0020aad8;

int32_t versionFraction(const Ramp& ramp, int32_t scale) { return ramp.length == 0 ? 0 : static_cast<int32_t>(int64_t(ramp.counter) * scale / ramp.length); }

int32_t versionAlpha(const MenusState& m) {
    const int32_t product = versionFraction(m.versionRamp, 0x80) * 0x80;
    return (product < 0 ? product + 0x7f : product) >> 7;
}

void versionFill(MenusState& m) {
    VersionPage& v = m.version;
    v.selected = 0;
    v.first = 0;
    int32_t count = 0;
    for (; count < static_cast<int32_t>(kVersionRows) && count < static_cast<int32_t>(m.versionList.size()); ++count) {
        const VersionRow& entry = m.versionList[static_cast<size_t>(count)];
        if (entry.id == 6) v.selected = count;
        v.rows[static_cast<size_t>(count)] = entry;
    }
    v.count = count;
    const int32_t low = v.selected - v.shown + 1;
    v.first = v.first < low ? low : std::min(v.first, v.selected);
}

void versionHints(MenusState& m, int32_t mode, int32_t left, int32_t right, int32_t third) {
    auto& out = m.version.hints;
    out[0] = mode;
    if (m.videoMode > 0) {
        out[2] = left != 0x55 ? left : 0x56;
        out[1] = right != 0x56 ? right : 0x55;
    } else {
        out[2] = right;
        out[1] = left;
    }
    out[3] = third;
}

bool nothingElse(const MenuWorld& w) {
    const MenusState& m = w.menus;
    if (m.page.ramp.state != 0 || m.versionRamp.state != 0 || m.dialogRamp.state != 0 || m.firstRunRamp.state != 0) return false;
    return m.pagePointers[4] == 0;
}

void startSystemConfiguration(MenuWorld& w) {
    Ramp& ramp = w.menus.page.ramp;
    if (ramp.state != 0) return;
    ramp.length = w.menus.menuLengths[0] + w.menus.body + w.clock.tail;
    Menus::show(ramp);
    Menus::hide(w.clock.vignetteRamp);
    Menus::show(w.head.greyRamp);
    appearance(w, true);
}

void mainMenu(MenuWorld& w, const MenuExternals& ext, std::vector<std::string>& notes, bool browserEnters) {
    MainMenu& menu = w.menus.mainMenu;
    Ramp& ramp = menu.ramp;
    tickRamp(ramp);
    const int32_t weight = w.clock.overlayLevel, mode = w.clock.mode;
    if (nothingElse(w)) {
        if (ramp.state == 0) {
            if (mode == 2 && weight == 0x80 - w.clock.tail) Menus::show(ramp);
        } else if (ramp.state == 2 && mode == 3 && weight == 0x80) Menus::hide(ramp);
    }
    if (ramp.state != 2 || !nothingElse(w) || w.clock.scene.leaving != 0) return;
    const uint32_t pressed = ext.pad.pressed;
    if (pressed & pad::Up) {
        const int32_t s = menu.selected - 1;
        if (s >= 0) {
            menu.selected = s;
            send(w.sounds, 6, 0xF);
        }
    } else if (pressed & pad::Down) {
        const int32_t s = menu.selected + 1;
        if (s < menu.count) {
            menu.selected = s;
            send(w.sounds, 6, 0xF);
        }
    } else if (pressed & pad::Cross) {
        if (menu.selected == 0 && mode == 0) {
            send(w.sounds, 4, 0xF);
            if (browserEnters) Menus::hide(ramp);
        } else if (menu.selected == 1) {
            send(w.sounds, 4, 4);
            startSystemConfiguration(w);
        }
    } else if (pressed & pad::Triangle) {
        Menus::versionOpen(w.menus, w.sounds);
    }
}

}

void Menus::versionOpen(MenusState& m, std::vector<SoundCommand>* sounds) {
    if (m.versionRamp.state != 0) return;
    send(sounds, 4, 0xF);
    m.version.job = kVersionJob;
    m.version.polls = 0;
    show(m.versionRamp);
}

void Menus::versionStep(MenusState& m, uint32_t pressed, std::vector<std::string>& notes, std::vector<SoundCommand>* sounds) {
    VersionPage& v = m.version;
    Ramp& ramp = m.versionRamp;
    tickRamp(ramp);
    if (ramp.state == 1 && ramp.counter == 1) {
        const bool done = v.polls >= 1;
        v.polls += 1;
        if (done) versionFill(m);
        else ramp.counter = 0;
    }
    if (ramp.state == 0 && ramp.changed != 0) v.panelOn = 0;
    const int32_t alpha = versionAlpha(m);
    if (ramp.state != 0) {
        v.panelOn = 1;
        v.panelAlpha = alpha;
    }
    m.versionDrawn = v;
    m.versionRampDrawn = ramp;
    m.versionDrawnValid = true;
    if (ramp.state == 0) return;
    // func_0022A7A8: a3 of a move is 0x57 when the row selected at entry has sub-rows, else 1 (movz at 0x0022A820).
    const uint16_t moveA3 = v.rows[static_cast<size_t>(std::clamp(v.selected, 0, int(kVersionRows) - 1))].subRows != 0 ? 0x57 : 1;
    versionHints(m, 1, 0x55, 1, moveA3);
    const int32_t up = v.selected == 0 ? 0 : static_cast<int32_t>(pad::Up);
    v.arrows = v.selected + 1 < v.count ? (up | static_cast<int32_t>(pad::Down)) : up;
    if (ramp.state != 2) return;
    if (pressed & pad::Up) {
        const int32_t s = v.selected - 1;
        if (s >= 0) {
            v.selected = s;
            send(sounds, 6, moveA3);
        }
        v.first -= v.selected < v.first ? 1 : 0;
    } else if (pressed & pad::Down) {
        const int32_t s = v.selected + 1;
        if (s < v.count) {
            v.selected = s;
            send(sounds, 6, moveA3);
        }
        v.first += v.selected < v.first + v.shown ? 0 : 1;
    } else if (pressed & pad::Triangle) {
        if (v.rows[static_cast<size_t>(std::clamp(v.selected, 0, int(kVersionRows) - 1))].subRows != 0)
            notes.push_back("the front page of a Version row (func_00228F68) is not modelled");
    } else if (pressed & pad::Circle) {
        send(sounds, 0xA);
        hide(ramp);
    }
}

void Menus::show(Ramp& ramp) {
    if (ramp.state == 0) {
        ramp.counter = 0;
        ramp.state = 1;
        ramp.changed = 1;
    }
}

void Menus::hide(Ramp& ramp) {
    if (ramp.state == 2) {
        ramp.changed = 1;
        ramp.state = 3;
        ramp.counter = ramp.length;
    }
}

void Menus::setMode(MenuWorld& w, int32_t mode) {
    Rect& fade = w.head.fade;
    w.clock.mode = mode;
    fade.y1 = w.height << 4;
    fade.x1 = w.width << 4;
    if (mode == 1) {
        w.clock.overlayLevel = 0;
        fade.colour[0] = fade.colour[1] = fade.colour[2] = 0xff;
    } else if (mode == 3) {
        fade.colour[0] = fade.colour[1] = fade.colour[2] = 0;
        w.clock.overlayLevel = 0x80;
        hide(w.clock.vignetteRamp);
    } else if (mode == 2 || mode == 4) {
        fade.colour[0] = fade.colour[1] = fade.colour[2] = 0;
        w.clock.overlayLevel = 0;
    }
}

void Menus::endOfFrame(MenuWorld& w, const MenuExternals& ext) {
    if (ext.configDirty && dirty(ext)) return;
    reloadItem0(w, ext);
}

void Menus::menuStep(MenuWorld& w, const MenuExternals& ext) {
    Ramp& ramp = w.clock.menuRamp;
    Ramp& cubes = w.cubes.ramp;
    tickRamp(ramp);
    if (ramp.state == 1) {
        if (ramp.counter == w.clock.tail) hide(cubes);
    } else if (ramp.state == 2 && (ext.pad.pressed & pad::Square)) {
        send(w.sounds, 0, 0x8000);
        send(w.sounds, 1, kPlaceholderA3, true);
        hide(ramp);
        show(cubes);
    }
}

void Menus::step(MenuWorld& w, MenuExternals& ext, std::vector<std::string>& notes) const {
    if (w.menus.firstRunRamp.state != 0) notes.push_back("firstRunRamp is not hidden: that page is not modelled");
    versionStep(w.menus, ext.pad.pressed, notes, w.sounds);
    configPage(w, ext, notes);
    mainMenu(w, ext, notes, m_options.browserEnters);
    tickRamp(w.menus.firstRunRamp);
    optionsDialog(w, ext, notes);
}

void Menus::between(MenuWorld& w, const MenuExternals& ext, std::vector<std::string>& notes) {
    if (w.clock.scene.leaving != 0 && w.menus.firstRunRamp.state == 0) {
        if (w.clock.mode == 0) setMode(w, 3);
        return;
    }
    if (w.menus.screenCode == ext.disc) {
        const Ramp& ramp = w.menus.mainMenu.ramp;
        if (ramp.state == 3 && ramp.changed != 0) {
            if (w.menus.screenCode != 0x74) w.menus.screenCode = 9999;
            w.clock.scene.leaving = 1;
            if (w.sounds) w.sounds->push_back(kLeaveSound);
        }
    } else notes.push_back("the disc state changed: the thread branches for a disc are not modelled");
}

}
