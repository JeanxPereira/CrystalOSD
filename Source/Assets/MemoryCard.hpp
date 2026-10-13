#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Assets/Bytes.hpp"

namespace assets {

struct CardStamp {
    uint8_t sec = 0;
    uint8_t min = 0;
    uint8_t hour = 0;
    uint8_t day = 0;
    uint8_t month = 0;
    uint16_t year = 0;
};

struct DirEntry {
    std::string name;
    uint16_t mode = 0;
    uint32_t length = 0;
    bool directory = false;
    CardStamp created;
    CardStamp modified;
};

struct CardInfo {
    enum State { None, Unformatted, Formatted };
    State state = None;
    uint32_t freeKb = 0;
    uint32_t displayKb = 0;
    uint32_t freeClusters = 0;
    uint32_t clusterBytes = 0;
    uint32_t rootEntries = 0;
};

class MemoryCard {
public:
    static constexpr size_t PlainSize = 8388608;
    static constexpr size_t RawSize = 8650752;

    static std::optional<MemoryCard> open(const std::filesystem::path& path, std::string* error = nullptr);
    static std::optional<MemoryCard> fromImage(View image, std::string* error = nullptr);

    const CardInfo& info() const { return info_; }
    std::vector<DirEntry> readDir(std::string_view path) const;
    std::optional<Bytes> readFile(std::string_view directory, std::string_view name) const;

private:
    MemoryCard() = default;
    bool parse(std::string& error);
    View cluster(uint32_t index) const;
    bool findDirectory(std::string_view path, uint32_t& first, uint32_t& count) const;
    Bytes directoryBytes(uint32_t first) const;

    Bytes pages_;
    std::vector<uint32_t> fat_;
    uint32_t pagesPerCluster_ = 0;
    uint32_t clusters_ = 0;
    uint32_t allocOffset_ = 0;
    uint32_t allocEnd_ = 0;
    uint32_t rootCluster_ = 0;
    CardInfo info_;
};

}
