#pragma once
#include <chrono>
#include <filesystem>
#include <optional>

#include "App/Host/SettingsStore.hpp"
#include "Scene/Cold/ColdTypes.hpp"

namespace app {

struct HostOptions {
    bool pal = false;
    std::optional<int> language;
    std::optional<int> aspect;
    std::optional<std::filesystem::path> card1, card2;
};

struct CardPaths {
    std::optional<std::filesystem::path> slot1, slot2;
};

CardPaths cardPaths(const HostOptions& options, const StoredSettings& stored);

scene::ColdInputs hostInputs(const HostOptions& options, std::chrono::system_clock::time_point now, const std::filesystem::path& settings, const std::chrono::time_zone& zone);

scene::ColdInputs hostInputs(const HostOptions& options, std::chrono::system_clock::time_point now, const StoredSettings& stored, const std::chrono::time_zone& zone);

}
