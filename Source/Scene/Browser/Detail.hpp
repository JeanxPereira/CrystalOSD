#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Scene/Browser/Saves.hpp"
#include "Scene/Clock/ConsoleSettings.hpp"

namespace scene::browser {

constexpr int32_t kCardDevice = 2;
constexpr int32_t kCardDeviceType = 2;
constexpr int32_t kOptionNotWritten = -1;

struct DetailSettings {
    ConsoleSettings console;
    bool pal = false;
    int32_t device = kCardDevice;
    int32_t deviceType = kCardDeviceType;
};

struct DetailPage {
    int32_t kind = 0;
    int32_t flags = 0;
    int32_t group = 0;
    int32_t length = 0;
    int32_t lineBreak = 0;
    std::string title;
    std::string date;
    std::array<int32_t, 16> colours{};
    int32_t transparency = 0;
    int32_t size = -1;
    bool fixedColours = false;
    std::vector<int32_t> options;
    std::array<int32_t, 8> enabled{kOptionNotWritten, kOptionNotWritten, kOptionNotWritten, kOptionNotWritten,
                                   kOptionNotWritten, kOptionNotWritten, kOptionNotWritten, kOptionNotWritten};
    std::vector<int32_t> timers;
};

std::string formatDate(int32_t year, int32_t month, int32_t day, int32_t format);
std::string formatTime(int32_t hour, int32_t minute, int32_t second, int32_t format);
std::string detailDate(const SaveRecord& record, const DetailSettings& settings);
std::optional<DetailPage> openDetail(const SaveRecord& record, const DetailSettings& settings);

}
