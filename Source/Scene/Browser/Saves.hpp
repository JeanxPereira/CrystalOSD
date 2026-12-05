#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace scene::browser {

struct SaveStamp {
    uint8_t sec = 0;
    uint8_t min = 0;
    uint8_t hour = 0;
    uint8_t day = 0;
    uint8_t month = 0;
    uint16_t year = 0;
};

struct SaveEntry {
    SaveStamp created;
    SaveStamp modified;
    uint32_t mode = 0;
    uint32_t size = 0;
    std::string name;
};

constexpr int32_t kSaveListLimit = 0x400;
constexpr int32_t kSaveWindow = 20;
constexpr int32_t kSaveKindError = 16;
constexpr int32_t kSaveKindSave = 17;
constexpr int32_t kCorruptedDataId = 57;
constexpr int32_t kErrorPicture = 11;

struct SaveList {
    std::vector<SaveEntry> kept;
    int32_t listCount = 0;
    int32_t window = 0;
};

struct SaveRecord {
    SaveEntry entry;
    std::string path;
    std::string iconName;
    bool modelled = false;
    int32_t kind = 0;
    int32_t messageId = 0;
    std::string title;
    int32_t lineBreak = 0;
    int32_t length = 0;
    int32_t lines = 1;
    int32_t group = 0;
    int32_t flags = 0;
    int32_t picture = -1;
    int32_t transparency = 0;
    int32_t sizeKb = -1;
    std::array<int32_t, 16> background{};
};

using SaveFileReader = std::function<std::optional<std::vector<uint8_t>>(const std::string& save, const std::string& file)>;

std::vector<SaveEntry> getDirEntries(const std::vector<SaveEntry>& card, int32_t recCount);
bool saveOlder(const SaveEntry& a, const SaveEntry& b);
std::vector<uint16_t> sortedOrder(const std::vector<SaveEntry>& entries);
SaveList listSaves(const std::vector<SaveEntry>& card, int32_t recCount, int32_t first);

struct SaveTitle {
    bool modelled = false;
    std::string text;
    int32_t lineBreak = 0;
};

SaveTitle saveTitle(const std::vector<uint8_t>& iconSys);
SaveRecord makeRecord(const SaveEntry& entry, const SaveFileReader& files);
std::vector<SaveRecord> makeRecords(const SaveList& list, int32_t first, const SaveFileReader& files);
void applyMessage(SaveRecord& record, const std::string& message);

}
