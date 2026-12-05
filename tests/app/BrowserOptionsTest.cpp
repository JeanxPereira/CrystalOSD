#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "App/Screens/BrowserSaves.hpp"
#include "Assets/MemoryCard.hpp"
#include "Scene/Browser/Devices.hpp"
#include "../Check.hpp"

using namespace scene::browser;
namespace fs = std::filesystem;

namespace {

std::vector<SaveEntry> listing(const assets::MemoryCard& card, const std::string& save) {
    std::vector<SaveEntry> out;
    for (const assets::DirEntry& e : card.readDir("/" + save)) {
        SaveEntry entry;
        entry.mode = e.mode;
        entry.size = e.length;
        entry.name = e.name;
        out.push_back(std::move(entry));
    }
    return out;
}

std::vector<std::string> saveNames(const assets::MemoryCard& card) {
    std::vector<std::string> out;
    for (const assets::DirEntry& e : card.readDir("/"))
        if (e.name != "." && e.name != "..") out.push_back(e.name);
    return out;
}

DeviceSlot slotOf(const assets::MemoryCard& card) {
    DeviceSlot slot;
    slot.state = CardState::Formatted;
    slot.kb = card.info().displayKb;
    const SaveList list = listSaves(app::cardDirectory(card), 0, 0);
    slot.hasSaves = list.listCount > 0;
    slot.listCount = list.listCount;
    slot.saves = makeRecords(list, 0, app::cardFiles(card));
    return slot;
}

int sizeFormula(const fs::path& scratch, const std::string& source) {
    const fs::path a = scratch / "size.ps2";
    fs::copy_file(source, a, fs::copy_options::overwrite_existing);
    const std::optional<assets::MemoryCard> card = assets::MemoryCard::open(a);
    CHECK(card.has_value());
    const std::vector<std::string> names = saveNames(*card);
    CHECK(names.size() == 3);
    for (const std::string& name : names) {
        const std::vector<SaveEntry> entries = listing(*card, name);
        CHECK(entries.size() == 4);
        CHECK(entries[0].name == "." && entries[1].name == "..");
        int32_t files = 0;
        for (const SaveEntry& e : entries)
            if ((e.mode & kEntryDirectory) == 0) files += static_cast<int32_t>((e.size + 1023) >> 10);
        CHECK(files == 2);
        CHECK(saveSizeKb(entries) == files + (4 + 1) / 2);
        CHECK(saveSizeKb(entries) == 4);
    }
    SaveEntry big;
    big.size = 1025;
    SaveEntry folder;
    folder.mode = 0x8427;
    folder.size = 99999;
    CHECK(saveSizeKb({big, folder, big}) == 2 + 2 + (3 + 1) / 2);
    CHECK(saveSizeKb({}) == 0);
    return 0;
}

int roundTrip(const fs::path& scratch, const std::string& source) {
    const fs::path a = scratch / "from.ps2", b = scratch / "to.ps2";
    fs::copy_file(source, a, fs::copy_options::overwrite_existing);
    fs::copy_file(source, b, fs::copy_options::overwrite_existing);
    std::optional<assets::MemoryCard> from = assets::MemoryCard::open(a);
    std::optional<assets::MemoryCard> to = assets::MemoryCard::open(b);
    CHECK(from && to);
    const std::vector<std::string> names = saveNames(*from);
    const uint32_t fullFree = to->info().freeKb;
    for (const std::string& name : names) CHECK(to->removeSave(name));
    CHECK(to->save());
    to = assets::MemoryCard::open(b);
    CHECK(to && saveNames(*to).empty());
    CHECK(to->info().freeKb == fullFree + 3 * 4 + 2);
    CHECK(to->readDir("/").size() == 2);

    const uint32_t emptyFree = to->info().freeKb;
    const std::string name = names[1];
    std::string error;
    CHECK(to->copySave(*from, name, &error));
    CHECK(!to->copySave(*from, name));
    CHECK(to->save(&error));
    to = assets::MemoryCard::open(b);
    CHECK(to.has_value());
    CHECK(saveNames(*to) == std::vector<std::string>{name});
    CHECK(to->info().freeKb == emptyFree - 4 - 1);
    const std::vector<assets::DirEntry> sourceEntries = from->readDir("/" + name), copied = to->readDir("/" + name);
    CHECK(sourceEntries.size() == copied.size());
    for (size_t i = 0; i < copied.size(); ++i) {
        CHECK(copied[i].name == sourceEntries[i].name && copied[i].length == sourceEntries[i].length && copied[i].mode == sourceEntries[i].mode);
        CHECK(copied[i].created.year == sourceEntries[i].created.year && copied[i].modified.sec == sourceEntries[i].modified.sec);
        if (copied[i].directory) continue;
        const std::optional<assets::Bytes> x = from->readFile("/" + name, copied[i].name), y = to->readFile("/" + name, copied[i].name);
        CHECK(x && y && *x == *y);
    }
    CHECK(saveSizeKb(listing(*to, name)) == saveSizeKb(listing(*from, name)));

    CHECK(to->removeSave(name));
    CHECK(to->save());
    to = assets::MemoryCard::open(b);
    CHECK(to && saveNames(*to).empty());
    CHECK(to->info().freeKb == emptyFree);
    CHECK(!to->readFile("/" + name, "icon.sys"));
    CHECK(to->copySave(*from, name) && to->copySave(*from, names[0]) && to->copySave(*from, names[2]));
    CHECK(to->removeSave(names[0]) && to->save());
    to = assets::MemoryCard::open(b);
    CHECK(to && saveNames(*to) == (std::vector<std::string>{names[1], names[2]}));
    for (const std::string& kept : saveNames(*to)) {
        const std::optional<assets::Bytes> x = from->readFile("/" + kept, "icon.sys"), y = to->readFile("/" + kept, "icon.sys");
        CHECK(x && y && *x == *y);
    }
    std::printf("browser options: copy and delete round trip equal\n");
    return 0;
}

struct Drive {
    Devices<scene::EeArithmetic>& grid;
    int32_t moves = 0;
    int32_t chimes = 0;
    void step(uint32_t pressed = 0, uint32_t repeating = 0, int32_t frames = 1) {
        for (int32_t i = 0; i < frames; ++i) {
            DevicesInput in;
            in.pad.pressed = i == 0 ? pressed : 0;
            in.pad.repeating = i == 0 ? repeating : 0;
            const DevicesOutput out = grid.step(in);
            for (const scene::SoundCommand& sound : out.sounds) {
                if (sound.a2 == 6) ++moves;
                if (sound.a2 == 9) ++chimes;
            }
        }
    }
};

int deleteInput(const fs::path& scratch, const std::string& source) {
    const fs::path path = scratch / "delete.ps2";
    fs::copy_file(source, path, fs::copy_options::overwrite_existing);
    std::optional<assets::MemoryCard> card = assets::MemoryCard::open(path);
    CHECK(card.has_value());
    DeviceSlots slots;
    slots[0] = slotOf(*card);
    CHECK(slots[0].listCount == 3);
    const std::string victim = slots[0].saves[1].entry.name;

    Devices<scene::EeArithmetic> grid(slots, false);
    OptionHost host;
    host.sizeKb = [&](int32_t, const SaveRecord& record) { return saveSizeKb(listing(*card, record.entry.name)); };
    host.remove = [&](int32_t, const SaveRecord& record) { return card->removeSave(record.entry.name) && card->save(); };
    grid.setOptionHost(host, [&](int32_t) { return slotOf(*card); });

    Drive pad{grid};
    pad.step(0, 0, 40);
    pad.step(0, browserpad::Right);
    pad.step(browserpad::Cross);
    pad.step(0, 0, 60);
    CHECK(!grid.onRoot());
    pad.step(0, 0, 1);
    pad.step(0, browserpad::Right);
    CHECK(grid.saveCursor() == 1);
    CHECK(grid.selectedSave() && grid.selectedSave()->entry.name == victim);
    pad.step(browserpad::Triangle);
    CHECK(grid.detail().active());
    CHECK(grid.detail().page()->size == -1);
    pad.step(0, 0, 3);
    CHECK(grid.detail().page()->size == 4);
    CHECK(grid.selectedSave()->sizeKb == 4);
    pad.step(0, 0, 40);
    for (int32_t i = 0; i < 3; ++i) pad.step(0, browserpad::Down);
    CHECK(grid.detail().selection() == 3 && grid.detail().page()->options[3] == kOptionDelete);
    pad.step(browserpad::Cross);
    CHECK(grid.detail().state() == kOptionDelete);
    pad.step(0, 0, 4);
    CHECK(grid.detail().sub() == 3 && grid.detail().answer() == 0);
    pad.step(browserpad::Cross);
    CHECK(grid.detail().state() == -1);
    CHECK(saveNames(*card).size() == 3);

    pad.step(0, 0, 3);
    pad.step(browserpad::Cross);
    pad.step(0, 0, 4);
    CHECK(grid.detail().state() == kOptionDelete && grid.detail().sub() == 3);
    pad.step(0, browserpad::Left);
    CHECK(grid.detail().answer() == 1);
    pad.step(browserpad::Cross);
    pad.step(0, 0, 1);
    CHECK(grid.detail().hint() == 463);
    CHECK(saveNames(*card).size() == 2);
    pad.step(0, 0, 60);
    CHECK(grid.detail().sub() == 9 && grid.detail().hint() == 28 && pad.chimes == 1);
    CHECK(grid.selectedSave()->entry.name == victim);
    pad.step(browserpad::Circle);
    CHECK(grid.selectedSave()->entry.name != victim);
    CHECK(grid.detail().sizeZero());
    pad.step(0, 0, 40);
    CHECK(!grid.detail().active());
    CHECK(grid.count() >= 1);

    const std::optional<assets::MemoryCard> reopened = assets::MemoryCard::open(path);
    CHECK(reopened.has_value());
    const std::vector<std::string> left = saveNames(*reopened);
    CHECK(left.size() == 2);
    for (const std::string& name : left) CHECK(name != victim);
    std::printf("browser options: delete through the dialog leaves %zu saves\n", left.size());
    return 0;
}

}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("browser options: no card given, skipped\n");
        return 0;
    }
    const bool keep = argc > 2;
    const fs::path scratch = keep ? fs::path(argv[2]) : fs::temp_directory_path() / "crystalosd-browser-options";
    fs::remove_all(scratch);
    fs::create_directories(scratch);
    if (const int code = sizeFormula(scratch, argv[1])) return code;
    if (const int code = roundTrip(scratch, argv[1])) return code;
    if (const int code = deleteInput(scratch, argv[1])) return code;
    if (!keep) fs::remove_all(scratch);
    return 0;
}
