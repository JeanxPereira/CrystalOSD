#pragma once
#include <memory>

#include "Scene/Browser/BrowserData.hpp"
#include "Scene/Cold/ColdData.hpp"
#include "Scene/Opening/OpeningData.hpp"
#include "Scene/Program/ProgramImage.hpp"
#include "Scene/Text/TextData.hpp"

namespace scene {

struct ProgramData {
    cold::ColdData cold;
    browser::BrowserData browser;
    opening::OpeningData opening;
    TextData text;
};

std::shared_ptr<const ProgramData> loadProgramData(const ProgramImage& program);

}
