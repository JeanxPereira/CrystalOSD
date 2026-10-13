#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "App/Screens/BrowserSaves.hpp"
#include "Scene/browser/Devices.hpp"
#include "Scene/browser/Saves.hpp"
#include "../Check.hpp"

using namespace scene::browser;

namespace {

SaveEntry entryOf(const std::string& name, uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t min, uint8_t sec, uint32_t mode = 0x8427) {
    SaveEntry e;
    e.name = name;
    e.mode = mode;
    e.modified = {sec, min, hour, day, month, year};
    return e;
}

std::vector<std::string> names(const std::vector<SaveEntry>& v) {
    std::vector<std::string> out;
    for (const SaveEntry& e : v) out.push_back(e.name);
    return out;
}

std::vector<uint8_t> fullWidth(const std::string& text) {
    std::vector<uint8_t> out;
    for (const char c : text) {
        uint16_t code = 0x8140;
        if (c >= '0' && c <= '9') code = static_cast<uint16_t>(0x824f + (c - '0'));
        else if (c >= 'A' && c <= 'Z') code = static_cast<uint16_t>(0x8260 + (c - 'A'));
        else if (c >= 'a' && c <= 'z') code = static_cast<uint16_t>(0x8281 + (c - 'a'));
        out.push_back(static_cast<uint8_t>(code >> 8));
        out.push_back(static_cast<uint8_t>(code & 0xff));
    }
    return out;
}

std::vector<uint8_t> iconSys(const std::vector<uint8_t>& title, uint16_t lineBreak, uint16_t background = 0, size_t size = 964) {
    std::vector<uint8_t> b(size, 0);
    std::memcpy(b.data(), "PS2D", 4);
    b[4] = static_cast<uint8_t>(background);
    b[6] = static_cast<uint8_t>(lineBreak);
    b[7] = static_cast<uint8_t>(lineBreak >> 8);
    for (size_t i = 0; i < title.size() && i < 64; ++i) b[192 + i] = title[i];
    for (const size_t at : {260u, 324u, 388u})
        if (at + 8 <= size) std::memcpy(b.data() + at, "list.ico", 8);
    return b;
}

std::vector<uint8_t> iconFile() {
    std::vector<uint8_t> b(0x28, 0);
    b[2] = 1;
    return b;
}

int unit() {
    {
        SaveEntry later = entryOf("later", 2024, 5, 3, 1, 2, 4);
        SaveEntry earlier = entryOf("earlier", 2024, 5, 3, 1, 2, 3);
        CHECK(saveOlder(earlier, later) && !saveOlder(later, earlier));
        CHECK(saveOlder(entryOf("day", 2024, 5, 2, 23, 59, 59), later));
        CHECK(saveOlder(entryOf("month", 2024, 4, 30, 23, 59, 59), later) && !saveOlder(later, entryOf("month", 2024, 4, 30, 23, 59, 59)));
        CHECK(saveOlder(entryOf("year", 2023, 12, 30, 23, 59, 59), later) && !saveOlder(later, entryOf("year", 2023, 12, 30, 23, 59, 59)));
        CHECK(sortedOrder({earlier, later}) == (std::vector<uint16_t>{1, 0}));
        CHECK(saveOlder(earlier, earlier));
        const std::vector<SaveEntry> ties = {entryOf("A", 2024, 5, 3, 1, 2, 3), entryOf("B", 2024, 5, 3, 1, 2, 3), entryOf("C", 2024, 5, 3, 1, 2, 3)};
        CHECK(sortedOrder(ties) == (std::vector<uint16_t>{2, 1, 0}));
        const std::vector<SaveEntry> mixed = {entryOf("A", 2024, 5, 3, 1, 2, 3), entryOf("B", 2025, 1, 1, 0, 0, 0), entryOf("C", 2024, 6, 1, 0, 0, 0)};
        CHECK(sortedOrder(mixed) == (std::vector<uint16_t>{1, 2, 0}));
    }
    {
        const std::vector<SaveEntry> card = {entryOf(".", 2024, 1, 1, 0, 0, 0), entryOf("X", 2024, 2, 1, 0, 0, 0), entryOf("..", 2024, 3, 1, 0, 0, 0), entryOf("Y", 2024, 4, 1, 0, 0, 0)};
        const SaveList list = listSaves(card, 0, 0);
        CHECK(names(list.kept) == (std::vector<std::string>{"Y", "X"}));
        CHECK(list.listCount == 2 && list.window == 2);
    }
    {
        std::vector<SaveEntry> card;
        for (int i = 0; i < 0x405; ++i) card.push_back(entryOf("S" + std::to_string(i), 2024, 1, 1, 0, 0, static_cast<uint8_t>(i % 60)));
        CHECK(getDirEntries(card, 0).size() == 0x400);
        CHECK(getDirEntries(card, 5).size() == 0x3fb);
        CHECK(getDirEntries({}, 0).empty());
        const std::vector<SaveEntry> few(card.begin(), card.begin() + 25);
        const SaveList list = listSaves(few, 0, 0);
        CHECK(list.listCount == 25 && list.window == 20);
        CHECK(listSaves(few, 0, 3).window == 23);
        CHECK(listSaves(few, 4, 0).listCount == 29);
        CHECK(listSaves(card, 0, 0).listCount == 0x400);
    }
    {
        SaveTitle t = saveTitle(iconSys(fullWidth("Alpha Beta"), 0));
        CHECK(t.modelled && t.text == "Alpha Beta" && t.lineBreak == 10);
        t = saveTitle(iconSys(fullWidth("Alpha Beta"), 12));
        CHECK(t.modelled && t.text == "Alpha Beta" && t.lineBreak == 6);
        t = saveTitle(iconSys(fullWidth("Alpha Beta"), 11));
        CHECK(t.modelled && t.text == "Alpha Beta" && t.lineBreak == 10);
        t = saveTitle(iconSys(fullWidth("Abcdefghij Klmnopqrstuvwxyz"), 0));
        CHECK(t.modelled && t.text == "Abcdefghij Klmnopqrstuvwxyz" && t.lineBreak == 16);
        t = saveTitle(iconSys(fullWidth("Abcdefghijklmnopqrstuvwxyzabcdef"), 30));
        CHECK(t.modelled && t.text.empty() && t.lineBreak == 0);
        t = saveTitle(iconSys({'H', 'e', 'l', 'l', 'o'}, 0));
        CHECK(t.modelled && t.text.empty() && t.lineBreak == 0);
        t = saveTitle(iconSys({0x82, 0x9b}, 0));
        CHECK(!t.modelled);
    }
    {
        const SaveEntry dir = entryOf("SAVE", 2024, 1, 1, 0, 0, 0);
        std::map<std::string, std::vector<uint8_t>> files;
        const SaveFileReader reader = [&files](const std::string& save, const std::string& file) -> std::optional<std::vector<uint8_t>> {
            const auto it = files.find(save + "/" + file);
            if (it == files.end()) return std::nullopt;
            return it->second;
        };
        CHECK(!makeRecord(dir, reader).modelled);
        files["SAVE/icon.sys"] = iconSys(fullWidth("Hello"), 0, 0, 900);
        SaveRecord r = makeRecord(dir, reader);
        CHECK(r.modelled && r.kind == kSaveKindError && r.messageId == kCorruptedDataId && r.group == 7 && r.flags == 0xa4);
        files["SAVE/icon.sys"] = iconSys(fullWidth("Hello"), 0, 3);
        CHECK(!makeRecord(dir, reader).modelled);
        files["SAVE/list.ico"] = iconFile();
        r = makeRecord(dir, reader);
        CHECK(r.modelled && r.kind == kSaveKindSave && r.title == "Hello" && r.group == 2 && r.flags == 0x24 && r.length == 5 && r.lines == 1 && r.path == "/SAVE");
        files["SAVE/list.ico"][2] = 2;
        r = makeRecord(dir, reader);
        CHECK(r.kind == kSaveKindError);
        applyMessage(r, "Corrupted Data");
        CHECK(r.length == 14 && r.lines == 1);
        files["SAVE/list.ico"] = iconFile();
        files["SAVE/icon.sys"][0] = 'X';
        CHECK(makeRecord(dir, reader).kind == kSaveKindError);
        files["SAVE/icon.sys"] = iconSys(fullWidth("Hello"), 0, 0);
        files["SAVE/icon.sys"][324] = 0;
        CHECK(makeRecord(dir, reader).kind == kSaveKindError);
        files["SAVE/icon.sys"] = iconSys(fullWidth("Hello"), 0, 0);
        files["SAVE/icon.sys"][14] = 1;
        CHECK((makeRecord(dir, reader).flags & 0x800) != 0);
        SaveEntry locked = dir;
        locked.mode |= 0x1000;
        CHECK(makeRecord(locked, reader).kind == kSaveKindError);
        SaveEntry ps1 = dir;
        ps1.name = "BISLPS-00009";
        CHECK(!makeRecord(ps1, reader).modelled);
        SaveEntry plain = dir;
        plain.mode = 0x8497;
        CHECK(!makeRecord(plain, reader).modelled);
    }
    {
        const PageLayout nine = pageLayout<scene::EeArithmetic>(9);
        CHECK(nine.cols == 4 && nine.rows == 3 && nine.f0 == 51.0f && nine.f4 == 38.0f && nine.d8 == 240.0f);
        CHECK(pageLayout<scene::EeArithmetic>(1).cols == 1 && pageLayout<scene::EeArithmetic>(4).cols == 2);
        CHECK(pageLayout<scene::EeArithmetic>(5).cols == 3 && pageLayout<scene::EeArithmetic>(15).cols == 4);
        const PageLayout many = pageLayout<scene::EeArithmetic>(25);
        CHECK(many.cols == 5 && many.rows == 4);
        DeviceSlots slots;
        slots[0].state = CardState::Formatted;
        slots[0].hasSaves = true;
        slots[0].listCount = 9;
        Devices<scene::EeArithmetic> devices(slots, false);
        CHECK(devices.saveItems().empty());
    }
    std::printf("browser saves: unit all equal\n");
    return 0;
}

struct Expected {
    std::string key;
    int count = 0;
    int window = 0;
    std::vector<std::string> lines;
};

int cards(const char* expectedPath, const std::string& directory) {
    std::ifstream in(expectedPath);
    CHECK(in.good());
    std::vector<Expected> all;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::istringstream words(line);
        std::string tag;
        words >> tag;
        if (tag == "card") {
            Expected e;
            words >> e.key >> e.count >> e.window;
            all.push_back(e);
        } else {
            CHECK(!all.empty());
            all.back().lines.push_back(line);
        }
    }
    CHECK(all.size() == 9);
    int compared = 0;
    for (const Expected& e : all) {
        std::string error;
        const std::optional<assets::MemoryCard> card = assets::MemoryCard::open(directory + "/hddosd-110U-browser-saves-" + e.key + ".ps2", &error);
        if (!card) std::fprintf(stderr, "%s: %s\n", e.key.c_str(), error.c_str());
        CHECK(card.has_value());
        const SaveList list = listSaves(app::cardDirectory(*card), 0, 0);
        CHECK(list.listCount == e.count);
        CHECK(list.window == e.window);
        std::vector<SaveRecord> records = makeRecords(list, 0, app::cardFiles(*card));
        CHECK(records.size() == e.lines.size());
        for (size_t i = 0; i < records.size(); ++i) {
            SaveRecord& r = records[i];
            if (r.kind == kSaveKindError) {
                CHECK(r.messageId == kCorruptedDataId);
                applyMessage(r, "Corrupted Data");
            }
            std::ostringstream got;
            got << "record " << i << " " << r.entry.name;
            if (!r.modelled) got << " unmodelled";
            else got << " " << r.kind << " " << r.flags << " " << r.group << " " << r.length << " " << r.lines << " " << r.lineBreak << " \"" << r.title << "\"";
            if (got.str() != e.lines[i]) std::fprintf(stderr, "%s: got    %s\n%s: wanted %s\n", e.key.c_str(), got.str().c_str(), e.key.c_str(), e.lines[i].c_str());
            CHECK(got.str() == e.lines[i]);
            ++compared;
        }
    }
    std::printf("browser saves: %d records of 9 cards all equal\n", compared);
    return 0;
}

}

int main(int argc, char** argv) {
    if (argc >= 4 && std::string(argv[1]) == "cards") return cards(argv[2], argv[3]);
    return unit();
}
