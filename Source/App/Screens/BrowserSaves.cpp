#include "App/Screens/BrowserSaves.hpp"

namespace app {

namespace {

scene::browser::SaveStamp stampOf(const assets::CardStamp& s) {
    return {s.sec, s.min, s.hour, s.day, s.month, s.year};
}

}

std::vector<scene::browser::SaveEntry> cardDirectory(const assets::MemoryCard& card) {
    std::vector<scene::browser::SaveEntry> out;
    for (const assets::DirEntry& e : card.readDir("/")) {
        if (e.name == "." || e.name == "..") continue;
        scene::browser::SaveEntry entry;
        entry.created = stampOf(e.created);
        entry.modified = stampOf(e.modified);
        entry.mode = e.mode;
        entry.size = e.directory ? 0 : e.length;
        entry.name = e.name;
        out.push_back(std::move(entry));
    }
    return out;
}

scene::browser::SaveFileReader cardFiles(const assets::MemoryCard& card) {
    return [&card](const std::string& save, const std::string& file) -> std::optional<std::vector<uint8_t>> {
        const std::optional<assets::Bytes> bytes = card.readFile("/" + save, file);
        if (!bytes) return std::nullopt;
        return std::vector<uint8_t>(bytes->begin(), bytes->end());
    };
}

}
