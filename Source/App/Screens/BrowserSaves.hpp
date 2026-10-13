#pragma once
#include <vector>

#include "Assets/MemoryCard.hpp"
#include "Scene/browser/Saves.hpp"

namespace app {

std::vector<scene::browser::SaveEntry> cardDirectory(const assets::MemoryCard& card);
scene::browser::SaveFileReader cardFiles(const assets::MemoryCard& card);

}
