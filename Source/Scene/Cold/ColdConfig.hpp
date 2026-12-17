#pragma once
#include <array>
#include <cstdint>

#include "Scene/Cold/ColdRamps.hpp"
#include "Scene/Cold/ColdTime.hpp"
#include "Scene/Cold/ColdTypes.hpp"
#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Menus/MenuData.hpp"

namespace scene {

struct ColdSettingsWords {
    uint32_t param = 0;
    uint32_t date = 0;
    uint32_t keyboard = 0;
};

struct ColdConfigOut {
    ConfigItems items{};
    std::array<ConfigEntry, 9> entries{};
    ConfigPage page;
    MainMenu menu;
    std::array<int32_t, 5> pages{};
    uint32_t param = 0;
};

ColdSettingsWords coldSettingsWords(const MenuData& data, const ColdInputs& inputs);

// The Options pages of System Configuration (HDD OSD 1.10U 0x2B3240, 0x2B44D0, 0x2B4660), the city count and items 20 to 29, as the program holds them.
OptionsDialog coldOptions(const MenuData& data);

ColdConfigOut coldConfig(const MenuData& data, const ColdSettingsWords& words, int videoMode, const ColdLengths& lengths, const ColdTimeOut& time, int selected = 0);

ColdConfigOut coldConfig(const MenuData& data, const ColdInputs& inputs, const ColdLengths& lengths, const ColdTimeOut& time);

}
