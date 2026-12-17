#include <algorithm>
#include <map>

#include "Scene/Program/Loaders.hpp"

namespace scene {

namespace {

constexpr uint32_t kParam = 0x371818, kDateWord = 0x37181C;
constexpr uint32_t kEntries = 0x2B2BF0;
constexpr uint32_t kPage = 0x2B2DE8;
constexpr uint32_t kMenu = 0x2B2E60;
constexpr uint32_t kPagePointers = 0x3701C0;
constexpr uint32_t kEntrySize = 0x38, kValueRowSize = 32;
constexpr uint32_t kTemplateFour = 0x2B2E88;
constexpr uint32_t kTemplateVideo = 0x2B2EC0;
constexpr uint32_t kTemplateMiddle = 0x2B2EF8;
constexpr uint32_t kTemplateLast = 0x2B2F30;
constexpr std::array<uint32_t, 3> kOptionPages{0x2B3240, 0x2B44D0, 0x2B4660};
constexpr uint32_t kCityCount = 0x2AE5A0, kItems = 0x409130;

struct Table {
    int32_t count;
    uint32_t table;
};

constexpr std::array<Table, 3> kVideoEntry{{{2, 0x2B25D0}, {7, 0x2B2610}, {7, 0x2B26F0}}};
constexpr std::array<Table, 3> kLastEntry{{{2, 0x2B2930}, {9, 0x2B2970}, {9, 0x2B2A90}}};

EntryCall callOf(uint32_t address) {
    switch (address) {
    case 0: return EntryCall::None;
    case 0x227D30: return EntryCall::AspectConfirm;
    case 0x226FD0: return EntryCall::AdjustEnter;
    case 0x227B90: return EntryCall::AdjustConfirm;
    case 0x227BE8: return EntryCall::AdjustCancel;
    case 0x228660: return EntryCall::ValueList;
    case 0x227AD0: return EntryCall::Editor;
    case 0x227420: return EntryCall::AdjustString;
    case 0x228470: return EntryCall::ItemString;
    case 0x227C60: return EntryCall::ItemStringJump;
    case 0x22CC58: return EntryCall::ItemChange;
    case 0x22CCC0: return EntryCall::ZoneChange;
    case 0x22CA80: return EntryCall::ZoneOpen;
    case 0x22CDB0: return EntryCall::ZoneHook;
    default: return EntryCall::Other;
    }
}

class Tables {
public:
    Tables(const ProgramImage& program, MenuData& data) : m_program(program), m_data(data) {}

    int32_t get(uint32_t address, int32_t rows) {
        if (rows <= 0 || address == 0) return -1;
        const auto found = m_ids.find(address);
        int32_t id;
        if (found == m_ids.end()) {
            id = static_cast<int32_t>(m_data.valueTables.size());
            m_ids.emplace(address, id);
            m_data.valueTables.emplace_back();
        } else {
            id = found->second;
        }
        std::vector<ValueRow>& table = m_data.valueTables[static_cast<size_t>(id)];
        for (uint32_t row = static_cast<uint32_t>(table.size()); row < static_cast<uint32_t>(rows); ++row) {
            const uint32_t at = address + kValueRowSize * row;
            table.push_back({m_program.integer(at), m_program.integer(at + 4)});
        }
        return id;
    }

private:
    const ProgramImage& m_program;
    MenuData& m_data;
    std::map<uint32_t, int32_t> m_ids;
};

bool readsRow(EntryCall call) { return call == EntryCall::ItemString || call == EntryCall::ItemStringJump; }

int32_t rowsOf(const ConfigEntry& e, int32_t count, bool options) {
    if (options) return e.rest[1] == EntryCall::ZoneChange ? count : std::max(count, e.valueIndex + 1);
    if (readsRow(e.stringCallback) || readsRow(e.frameCallback)) return std::max(count, e.valueIndex + 1);
    if (e.stringCallback == EntryCall::ValueList || e.frameCallback == EntryCall::ValueList) return count;
    return 0;
}

ConfigEntry entryAt(const ProgramImage& p, Tables& tables, uint32_t at, bool options, bool ownTable = true) {
    ConfigEntry e;
    e.id = p.integer(at);
    e.valueCount = p.integer(at + 4);
    e.valueIndex = p.integer(at + 8);
    e.item = p.integer(at + 12);
    e.enter = callOf(p.word(at + 0x14));
    e.stringCallback = callOf(p.word(at + 0x18));
    e.frameCallback = callOf(p.word(at + 0x1C));
    e.confirm = callOf(p.word(at + 0x20));
    e.cancel = callOf(p.word(at + 0x24));
    e.focus = callOf(p.word(at + 0x28));
    for (uint32_t i = 0; i < 3; ++i) e.rest[i] = callOf(p.word(at + 0x2C + 4 * i));
    if (ownTable) e.tableId = tables.get(p.word(at + 0x10), rowsOf(e, e.valueCount, options));
    return e;
}

PageRecord pageAt(const ProgramImage& p, uint32_t at) {
    PageRecord r;
    r.word0 = p.integer(at);
    r.count = p.integer(at + 8);
    r.titleWidth = p.integer(at + 12);
    r.selected = p.integer(at + 0x10);
    r.word14 = p.integer(at + 0x14);
    r.level = p.integer(at + 0x18);
    r.word2c = p.integer(at + 0x2C);
    r.word30 = p.integer(at + 0x30);
    r.glow = p.integer(at + 0x34);
    return r;
}

}

MenuData loadMenuData(const ProgramImage& p) {
    MenuData d;
    Tables tables(p, d);
    for (size_t i = 0; i < d.entries.size(); ++i) d.entries[i] = entryAt(p, tables, kEntries + kEntrySize * static_cast<uint32_t>(i), false);
    d.page = pageAt(p, kPage);
    d.page.firstEntry = static_cast<int32_t>((int64_t(p.word(kPage + 4)) - kEntries) / kEntrySize);
    d.menu = {p.integer(kMenu), p.integer(kMenu + 8), p.integer(kMenu + 12), p.integer(kMenu + 0x10), p.integer(kMenu + 0x14)};
    const uint32_t items = p.word(kMenu + 4);
    for (int32_t n = 0; n < d.menu.count; ++n) d.mainMenuIds.push_back(p.integer(items + 16u * static_cast<uint32_t>(n)));
    for (size_t i = 0; i < d.pageWords.size(); ++i) d.pageWords[i] = p.integer(kPagePointers + 4 * static_cast<uint32_t>(i));

    d.templateFour = entryAt(p, tables, kTemplateFour, false);
    d.templateVideo = entryAt(p, tables, kTemplateVideo, false, false);
    d.templateMiddle = entryAt(p, tables, kTemplateMiddle, false);
    d.templateLast = entryAt(p, tables, kTemplateLast, false, false);
    for (size_t m = 0; m < 3; ++m) {
        d.videoValues[m] = {kVideoEntry[m].count, tables.get(kVideoEntry[m].table, rowsOf(d.templateVideo, kVideoEntry[m].count, false))};
        d.lastValues[m] = {kLastEntry[m].count, tables.get(kLastEntry[m].table, rowsOf(d.templateLast, kLastEntry[m].count, false))};
    }

    for (size_t n = 0; n < kOptionPages.size(); ++n) {
        const uint32_t at = kOptionPages[n];
        OptionsPageData& o = d.optionPages[n];
        o.page = pageAt(p, at);
        o.offset = p.integer(at + 0x38);
        for (uint32_t i = 0; i < 4; ++i) o.hints[i] = p.integer(at + 0x40 + 4 * i);
        const uint32_t rows = p.word(at + 4);
        for (int32_t r = 0; r < o.page.count; ++r) {
            const ConfigEntry row = entryAt(p, tables, rows + kEntrySize * static_cast<uint32_t>(r), true);
            std::vector<int32_t> words;
            for (int32_t v = 0; v < row.valueCount; ++v) words.push_back(d.valueTables.at(static_cast<size_t>(row.tableId)).at(static_cast<size_t>(v)).word);
            o.rows.push_back(row);
            o.words.push_back(std::move(words));
        }
    }

    d.settingsParam = p.word(kParam);
    d.settingsDate = p.word(kDateWord);
    for (size_t i = 0; i < d.items.size(); ++i) d.items[i] = p.integer(kItems + 4 * static_cast<uint32_t>(i));
    d.cities = p.integer(kCityCount);
    return d;
}

}
