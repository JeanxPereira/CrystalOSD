#pragma once
#include "Scene/Program/ProgramData.hpp"

namespace scene {

cold::ColdData loadColdData(const ProgramImage& program);
browser::BrowserData loadBrowserData(const ProgramImage& program, const TextData& text);
TextData loadTextData(const ProgramImage& program);
opening::OpeningData loadOpeningData(const ProgramImage& program);

}
