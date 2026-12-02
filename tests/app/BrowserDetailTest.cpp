#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "App/Screens/BrowserSaves.hpp"
#include "Scene/Browser/Detail.hpp"
#include "Scene/Browser/Saves.hpp"
#include "../Check.hpp"

using namespace scene::browser;

namespace {

SaveRecord saveOf(int32_t kind, int32_t flags, SaveStamp modified) {
    SaveRecord r;
    r.modelled = true;
    r.kind = kind;
    r.flags = flags;
    r.group = 1;
    r.title = "Title";
    r.length = 5;
    r.lineBreak = 50;
    r.picture = kind == kSaveKindError ? kErrorPicture : -1;
    r.transparency = 64;
    for (size_t i = 0; i < r.background.size(); ++i) r.background[i] = static_cast<int32_t>(i);
    r.entry.modified = modified;
    return r;
}

template <class T>
std::string joined(const T& values) {
    std::string out;
    for (const auto v : values) out += (out.empty() ? "" : ",") + std::to_string(v);
    return out;
}

std::string hexOf(const std::string& text) {
    if (text.empty()) return "-";
    std::string out;
    char b[3];
    for (const char c : text) {
        std::snprintf(b, sizeof b, "%02x", static_cast<unsigned char>(c));
        out += b;
    }
    return out;
}

int unit() {
    CHECK(formatDate(2026, 6, 30, 0) == "2026/06/30");
    CHECK(formatDate(2026, 6, 30, 1) == "06/30/2026");
    CHECK(formatDate(2026, 6, 30, 2) == "30/06/2026");
    CHECK(formatDate(2026, 6, 30, 3).empty());
    CHECK(formatDate(-1, 0, 0, 0) == "\ap@0----\ap00/\ap@0--\ap00/\ap@0--\ap00");
    CHECK(formatDate(-1, 0, 0, 2) == "\ap@0--\ap00/\ap@0--\ap00/\ap@0----\ap00");
    CHECK(formatTime(7, 5, 9, 0) == "\ap@0 7\ap00:05:09");
    CHECK(formatTime(0, 0, 0, 1) == "\ap@012\ap00:00:00 \ar0.80\ap@AA\ap00M\ar0.00");
    CHECK(formatTime(12, 30, 0, 1) == "\ap@012\ap00:30:00 \ar0.80\ap@AP\ap00M\ar0.00");
    CHECK(formatTime(23, 0, 0, 1) == "\ap@011\ap00:00:00 \ar0.80\ap@AP\ap00M\ar0.00");
    CHECK(formatTime(-1, 0, 0, 0) == "\ap@0--\ap00:\ap@0--\ap00:\ap@0--\ap00");
    CHECK(formatTime(1, 0, 0, 2).empty());

    const SaveStamp stamp{45, 30, 8, 1, 7, 2026};
    DetailSettings base;
    CHECK(detailDate(saveOf(kSaveKindSave, 0x24, stamp), base) == "2026/06/30 \ap@023\ap00:30:45");
    DetailSettings summer = base;
    summer.settingsWord = 1u << 29;
    CHECK(detailDate(saveOf(kSaveKindSave, 0x24, stamp), summer) == "2026/07/01 \ap@0 0\ap00:30:45");
    DetailSettings other = base;
    other.deviceType = 3;
    CHECK(detailDate(saveOf(kSaveKindSave, 0x24, stamp), other) == "\ap@0----\ap00/\ap@0--\ap00/\ap@0--\ap00 \ap@0--\ap00:\ap@0--\ap00:\ap@0--\ap00");
    other.device = 12;
    CHECK(detailDate(saveOf(kSaveKindSave, 0x24, stamp), other) == "2026/06/30 \ap@023\ap00:30:45");
    CHECK(detailDate(saveOf(13, 0x24, stamp), base).empty());

    const auto save = openDetail(saveOf(kSaveKindSave, 0x24, stamp), base);
    CHECK(save.has_value());
    CHECK(save->lineBreak == 48 && !save->fixedColours && save->transparency == 64 && save->colours[15] == 15);
    CHECK(joined(save->options) == "0,6,7,1,2" && joined(save->enabled) == "1,1,-1,-1,-1,-1,1,0" && joined(save->timers) == "30,30,30,30,30");
    DetailSettings pal = base;
    pal.pal = true;
    CHECK(joined(openDetail(saveOf(kSaveKindSave, 0x24, stamp), pal)->timers) == "25,25,25,25,25");
    CHECK(joined(openDetail(saveOf(kSaveKindSave, 0xa4, stamp), base)->enabled) == "0,1,-1,-1,-1,-1,0,0");
    DetailSettings far = base;
    far.device = 10;
    CHECK(openDetail(saveOf(15, 0x24, stamp), far)->enabled[7] == 1);
    CHECK(openDetail(saveOf(kSaveKindSave, 0x24, stamp), far)->enabled[7] == 0);
    const auto error = openDetail(saveOf(kSaveKindError, 0xa4, stamp), base);
    CHECK(error->fixedColours && error->transparency == 115 && joined(error->colours) == "20,20,60,0,20,20,60,0,20,20,60,0,20,20,60,0");
    CHECK(!openDetail(saveOf(1, 0x24, stamp), base).has_value());
    CHECK(!openDetail(saveOf(12, 0x24, stamp), base).has_value());
    CHECK(!openDetail(saveOf(0, 0x24, stamp), base).has_value());
    CHECK(!openDetail(saveOf(14, 0x24, stamp), base).has_value());
    CHECK(!openDetail(saveOf(kSaveKindSave, 0x10024, stamp), base).has_value());
    SaveRecord unmodelled = saveOf(kSaveKindSave, 0x24, stamp);
    unmodelled.modelled = false;
    CHECK(!openDetail(unmodelled, base).has_value());
    std::printf("browser detail: unit checks pass\n");
    return 0;
}

int cards(const char* expectedPath, const std::string& directory) {
    std::ifstream in(expectedPath);
    CHECK(in.good());
    std::string key;
    std::vector<SaveRecord> records;
    int compared = 0, cardsSeen = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::istringstream words(line);
        std::string tag;
        words >> tag;
        if (tag == "card") {
            words >> key;
            std::string error;
            const std::optional<assets::MemoryCard> card = assets::MemoryCard::open(directory + "/hddosd-110U-browser-detail-" + key + ".ps2", &error);
            if (!card) std::fprintf(stderr, "%s: %s\n", key.c_str(), error.c_str());
            CHECK(card.has_value());
            const SaveList list = listSaves(app::cardDirectory(*card), 0, 0);
            records = makeRecords(list, 0, app::cardFiles(*card));
            for (SaveRecord& r : records)
                if (r.kind == kSaveKindError) applyMessage(r, "Corrupted Data");
            ++cardsSeen;
            continue;
        }
        CHECK(tag == "open");
        std::string name;
        DetailSettings settings;
        int pal = 0;
        words >> name >> settings.settingsWord >> settings.dateWord >> pal >> settings.device >> settings.deviceType;
        settings.pal = pal != 0;
        const SaveRecord* record = nullptr;
        for (const SaveRecord& r : records)
            if (r.entry.name == name) record = &r;
        CHECK(record != nullptr);
        const std::optional<DetailPage> page = openDetail(*record, settings);
        CHECK(page.has_value());
        std::ostringstream got;
        got << "open " << name << " " << settings.settingsWord << " " << settings.dateWord << " " << pal << " " << settings.device << " " << settings.deviceType << " "
            << page->kind << " " << page->flags << " " << page->group << " " << page->length << " " << page->lineBreak << " " << page->transparency << " "
            << (page->fixedColours ? 1 : 0) << " " << joined(page->colours) << " " << joined(page->options) << " " << joined(page->enabled) << " "
            << joined(page->timers) << " " << hexOf(page->date) << " \"" << page->title << "\"";
        if (got.str() != line) std::fprintf(stderr, "%s: got    %s\n%s: wanted %s\n", key.c_str(), got.str().c_str(), key.c_str(), line.c_str());
        CHECK(got.str() == line);
        ++compared;
    }
    CHECK(cardsSeen == 3 && compared == 9);
    std::printf("browser detail: %d openings of %d cards all equal\n", compared, cardsSeen);
    return 0;
}

}

int main(int argc, char** argv) {
    if (argc >= 4 && std::string(argv[1]) == "cards") return cards(argv[2], argv[3]);
    return unit();
}
