#pragma once
#include <memory>

#include "Scene/Browser/BrowserData.hpp"
#include "Scene/Opening/OpeningData.hpp"
#include "Scene/Program/ProgramImage.hpp"

namespace scene {

struct ProgramData {
    browser::BrowserData browser;
    opening::OpeningData opening;
};

std::shared_ptr<const ProgramData> loadProgramData(const ProgramImage& program);

}
