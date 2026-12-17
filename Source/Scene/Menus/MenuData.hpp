#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Scene/Menus/MenuTypes.hpp"

namespace scene {

// One row of an entry's value table: the item word the value stands for and its string id.
struct ValueRow {
    int32_t word = 0, stringId = 0;
};

// A page record as the program holds it, without its entries pointer.
struct PageRecord {
    int32_t word0 = 0, firstEntry = 0, count = 0, titleWidth = 0, selected = 0, word14 = 0, level = 0, word2c = 0, word30 = 0, glow = 0;
};

struct MainMenuRecord {
    int32_t word0 = 0, count = 0, word0c = 0, selected = 0, word14 = 0;
};

// The value count and table of the Video and Last entries for one video mode.
struct ModeValues {
    int32_t count = 0, tableId = -1;
};

struct OptionsPageData {
    PageRecord page;
    int32_t offset = 0;
    std::array<int32_t, 4> hints{};
    std::vector<ConfigEntry> rows;
    std::vector<std::vector<int32_t>> words;
};

// System Configuration's static data, loaded once. Entries refer to `valueTables` by index.
struct MenuData {
    static constexpr size_t kItems = 30;

    std::array<ConfigEntry, 9> entries{};
    PageRecord page;
    MainMenuRecord menu;
    std::vector<int32_t> mainMenuIds;
    ConfigEntry templateFour, templateVideo, templateMiddle, templateLast;
    std::array<ModeValues, 3> videoValues{}, lastValues{};
    std::vector<std::vector<ValueRow>> valueTables;
    std::array<OptionsPageData, 3> optionPages{};
    std::array<int32_t, 5> pageWords{};
    uint32_t settingsParam = 0, settingsDate = 0;
    std::array<int32_t, kItems> items{};
    int32_t cities = 0;
};

}
