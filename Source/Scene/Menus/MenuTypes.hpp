#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Scene/Clock/ClockState.hpp"
#include "Scene/Clock/ConsoleClock.hpp"
#include "Scene/Clock/FrameHead.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Math/Ramp.hpp"
#include "Scene/Clock/Rods.hpp"
#include "Scene/Sound.hpp"

namespace scene {

// The pad words the pad reader (HDD func_00235EB0) leaves at 0x00370330: held, pressed, released, repeating.
struct PadWords {
    uint32_t held = 0, pressed = 0, released = 0, repeating = 0;
    bool operator==(const PadWords&) const = default;
};
// The bits the menus' code tests.
namespace pad {
constexpr uint32_t Triangle = 0x10, Cross = 0x20, Circle = 0x40, Square = 0x80;
constexpr uint32_t Up = 0x1000, Right = 0x2000, Down = 0x4000, Left = 0x8000;
}

// The callbacks of an entry that the menus' code tells apart; any other function is Other, none is None.
enum class EntryCall : uint8_t {
    None, AspectConfirm, AdjustEnter, AdjustConfirm, AdjustCancel, ValueList, Editor, AdjustString, ItemString, ItemStringJump,
    ItemChange, ZoneChange, ZoneOpen, ZoneHook, Other
};

// One entry of System Configuration's list; `tableId` is its value table in MenuData::valueTables, -1 when it has none.
struct ConfigEntry {
    int32_t id = 0, valueCount = 0, valueIndex = 0, item = 0;
    int32_t tableId = -1;
    EntryCall enter = EntryCall::None, stringCallback = EntryCall::None, frameCallback = EntryCall::None, confirm = EntryCall::None, cancel = EntryCall::None,
              focus = EntryCall::None;
    std::array<EntryCall, 3> rest{};
    bool operator==(const ConfigEntry&) const = default;
};
// Level 0 the list, 1 inside an entry, 2 waiting for the save.
struct ConfigPage {
    int32_t word0 = 0;
    int32_t firstEntry = 0;
    int32_t count = 0, titleWidth = 0, selected = 0, word14 = 0, level = 0;
    Ramp ramp;
    int32_t word2c = 0, word30 = 0, glow = 0;
    bool operator==(const ConfigPage&) const = default;
};
struct MainMenu {
    int32_t word0 = 0;
    int32_t count = 0, word0c = 0, selected = 0, word14 = 0;
    Ramp ramp;
    bool operator==(const MainMenu&) const = default;
};
struct AdjustField {
    int32_t item = 0, lowest = 0, highest = 0;
    bool operator==(const AdjustField&) const = default;
};
// The frame rate, the arrow's divisor, the ring's pulse, the standing cube's pulse.
struct ListConstants { float rate = 0, divisor = 0, pulse = 0, standing = 0; };
// D_0037029C, D_003702A0, D_003702A4 (R4): the list entries' crossfade.
struct ListFade {
    int32_t first = 128, second = 0, secondIndex = 0;
    bool operator==(const ListFade&) const = default;
};
using ConfigItems = std::array<int32_t, 20>;

// One row of the Version page's table (HDD 0x00404D48, 0x10 a row): the module's name as a language string id,
// its version string, the module's sub-row count (func_002086A8) and its id in the module table.
struct VersionRow {
    int32_t label = 0;
    std::string value;
    int32_t subRows = 0, id = 0;
    bool operator==(const VersionRow&) const = default;
};
constexpr size_t kVersionRows = 0x20;
// The record (title, count, shown rows, selected, first shown), the job
// handle, the button panel words (func_002266C0, func_002266C8, func_002266E0, func_002266D0) and how long the job has been asked.
struct VersionPage {
    int32_t title = 0x59, count = 0, shown = 6, selected = 0, first = 0;
    std::array<VersionRow, kVersionRows> rows{};
    int32_t job = 0;
    int32_t panelOn = 0, panelAlpha = 0, arrows = 0;
    std::array<int32_t, 4> hints{1, 1, 1, 1};
    int32_t polls = 0;
    bool operator==(const VersionPage&) const = default;
};

// HDD OSD 1.10U 0x2B3240, 0x2B44D0, 0x2B4660: an Options page of System Configuration. `page` has the layout of ConfigPage (word2c and
// word30 are the centre and top overrides, glow the pulse); `offset` is page + 56, `hints` page + 64..76; `words` the item word of
// each value of each row (the value table's first word).
struct OptionsPage {
    ConfigPage page;
    int32_t offset = 0;
    std::array<int32_t, 4> hints{1, 1, 1, 1};
    std::vector<ConfigEntry> rows;
    std::vector<std::vector<int32_t>> words;
};
// The dialog's state: the page pushed (D_00370230), the page open (D_003701C4[3]), the crossfade ramps of the rows (D_002B3010 the
// one fading out, D_002B3020 the one fading in), the row left (D_003709A0[59]), the page's focus (D_003701E0), the guide's flag (D_0037013C[1]) and
// alpha (D_0037013C[0]), the Time Zone's second-line toggle (D_003701FC[1]) and configuration items 20 to 29.
struct OptionsDialog {
    std::array<OptionsPage, 3> pages;
    int32_t pushed = -1, current = -1;
    Ramp fading, fresh;
    int32_t leftRow = 0, focused = 0, panelOn = 0, panelAlpha = 0, toggle = 0, cities = 0;
    std::array<int32_t, 10> items{};
};
constexpr int32_t kOptionsClock = 0, kOptionsKeyboard = 1, kOptionsMouse = 2;
// The non-zero word the first of MenusState::pagePointers holds: the page buffer is in use.
constexpr int32_t kPageBufferInUse = 1;

// What the menus own; the clock owns the rest of what they write (MenuWorld).
struct MenusState {
    OptionsDialog options;
    ConfigPage page;
    std::array<ConfigEntry, 9> entries{};
    MainMenu mainMenu;
    Ramp versionRamp, dialogRamp, firstRunRamp;
    VersionPage version;
    std::vector<VersionRow> versionList;
    VersionPage versionDrawn;
    Ramp versionRampDrawn;
    bool versionDrawnValid = false;
    std::array<int32_t, 5> pagePointers{};
    int32_t entryActive = 0;
    std::array<int32_t, 3> menuLengths{};
    ListConstants listConstants;
    int32_t screenCode = 0;
    std::array<AdjustField, 6> adjustFields{};
    std::optional<int32_t> configGate;
    ListFade listFade;
    int32_t body = 0;
    int32_t videoMode = 0;
};

// Pulse, pulsed place, position, left to go, speed, slowing.
struct CubeList { float pulse = 0; int32_t pulsed = 0, position = 0, left = 0, speed = 0, slowing = 0; };
struct CubeColours { Colour selected{}, plain{}, live{}; };
// The cubes' state; the spin is ClockState::spin.
struct CubeState {
    Ramp ramp;
    CubeList list;
    CubeColours colours;
    RodRecord record;
    std::array<float, 6> constants{};
    std::array<float, 2> centreFactors{};
    Mat4 view{}, screen{};
    Colour layerClear{};
    Rect added, half, chain;
};

// Taken from outside every frame.
struct MenuExternals {
    PadWords pad;
    int32_t disc = 0;
    std::optional<std::array<int32_t, 3>> configDirty;
    std::optional<std::array<int32_t, 6>> rtcMirror;
    std::optional<std::array<uint32_t, 2>> mechaconParam;
};

// Everything the menus' code reads and writes; configuration item 0 is items[0] (the same word, 0x00409130).
struct MenuWorld {
    ClockState& clock;
    HeadState& head;
    Ramp& spriteFade;
    MenusState& menus;
    CubeState& cubes;
    ConfigItems& items;
    int32_t width = 640, height = 224;
    std::vector<SoundCommand>* sounds = nullptr;
    std::optional<DateWords>* rtcWrite = nullptr;
};

}
