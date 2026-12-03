#include "Scene/Browser/Saves.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace scene::browser {

namespace {

constexpr uint32_t kModeDirectory = 0x20;
constexpr uint32_t kModeLocked = 0x1000;
constexpr size_t kIconSysMinimum = 964;
constexpr size_t kNameFields[] = {260, 324, 388};
constexpr size_t kBackgroundAt = 16;
constexpr size_t kTitleAt = 192;
constexpr size_t kTitleBytes = 64;
constexpr size_t kIconNameBytes = 32;
constexpr size_t kMaxPairs = 33;
constexpr uint16_t kSpace = 0x8140;
constexpr int32_t kMaxLineChars = 16;
constexpr size_t kSecondLineBytes = 36;

// HDD OSD 0x2BB800: the 95 full-width codes of the characters 0x20 to 0x7E (the table 0x24A4D0 searches).
constexpr std::array<uint16_t, 95> kFullWidth = {
    0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0x8166, 0x8169, 0x816a, 0x8196, 0x817b, 0x8143, 0x817c, 0x8144, 0x815e,
    0x824f, 0x8250, 0x8251, 0x8252, 0x8253, 0x8254, 0x8255, 0x8256, 0x8257, 0x8258, 0x8146, 0x8147, 0x8183, 0x815c, 0x8184, 0x8148,
    0x8197, 0x8260, 0x8261, 0x8262, 0x8263, 0x8264, 0x8265, 0x8266, 0x8267, 0x8268, 0x8269, 0x826a, 0x826b, 0x826c, 0x826d, 0x826e,
    0x826f, 0x8270, 0x8271, 0x8272, 0x8273, 0x8274, 0x8275, 0x8276, 0x8277, 0x8278, 0x8279, 0x816d, 0x0000, 0x816e, 0x814f, 0x8151,
    0x8165, 0x8281, 0x8282, 0x8283, 0x8284, 0x8285, 0x8286, 0x8287, 0x8288, 0x8289, 0x828a, 0x828b, 0x828c, 0x828d, 0x828e, 0x828f,
    0x8290, 0x8291, 0x8292, 0x8293, 0x8294, 0x8295, 0x8296, 0x8297, 0x8298, 0x8299, 0x829a, 0x816f, 0x8162, 0x8170, 0x0000};

enum class Pair { Kept, Single, Unmodelled };

// HDD OSD 0x249EA8 as 0x24A0C0 uses it: the pairs the full-width table covers are kept, a pair that starts below 0x81
// is read as one byte and becomes 0x8140.
Pair classify(uint8_t lead, uint8_t trail) {
    const uint32_t code = (uint32_t(lead) << 8) | trail;
    if (code == kSpace || (code >= 0x824f && code <= 0x8258) || (code >= 0x8260 && code <= 0x8279) || (code >= 0x8281 && code <= 0x829a)) return Pair::Kept;
    return lead < 0x81 ? Pair::Single : Pair::Unmodelled;
}

struct Pairs {
    bool modelled = true;
    bool zeroed = false;
    std::vector<uint8_t> bytes;
};

// HDD OSD 0x24A0C0: the 64 title bytes in pairs, at most 33.
Pairs readPairs(const std::vector<uint8_t>& title) {
    Pairs out;
    std::vector<uint8_t> src(title.begin(), title.end());
    src.insert(src.end(), 4, 0);
    size_t at = 0;
    size_t pairs = 0;
    do {
        switch (classify(src[at], src[at + 1])) {
        case Pair::Kept:
            out.bytes.push_back(src[at]);
            out.bytes.push_back(src[at + 1]);
            at += 2;
            break;
        case Pair::Single:
            out.bytes.push_back(0x81);
            out.bytes.push_back(0x40);
            out.zeroed = true;
            at += 1;
            break;
        case Pair::Unmodelled:
            out.modelled = false;
            return out;
        }
        ++pairs;
    } while (pairs < kMaxPairs && src[at] != 0);
    out.bytes.resize(std::min(out.bytes.size(), kTitleBytes));
    return out;
}

uint16_t pairAt(const std::vector<uint8_t>& t, size_t i) {
    const uint8_t hi = 2 * i < t.size() ? t[2 * i] : 0;
    const uint8_t lo = 2 * i + 1 < t.size() ? t[2 * i + 1] : 0;
    return static_cast<uint16_t>((hi << 8) | lo);
}

void removePair(std::vector<uint8_t>& t, size_t at) {
    if (at + 2 <= t.size()) t.erase(t.begin() + static_cast<ptrdiff_t>(at), t.begin() + static_cast<ptrdiff_t>(at + 2));
    else t.resize(std::min(t.size(), at));
}

// HDD OSD 0x24A2D8: the break of a title that names none; the title is edited in place.
int32_t autoBreak(std::vector<uint8_t>& t) {
    if (t.size() % 2 != 0 || t.empty()) return 0;
    int32_t n = static_cast<int32_t>(t.size() / 2);
    while (pairAt(t, 0) == kSpace) {
        removePair(t, 0);
        --n;
    }
    if (n == 0) return 0;
    if (pairAt(t, static_cast<size_t>(n - 1)) == kSpace) {
        do {
            t.resize(2 * static_cast<size_t>(n - 1));
            --n;
        } while (pairAt(t, static_cast<size_t>(n - 1)) == kSpace);
    }
    if (n < 17) return 2 * n;
    int32_t at;
    if (pairAt(t, 16) == kSpace) {
        at = 32;
    } else {
        const int32_t low = n - 16;
        int32_t probe = 16;
        while (true) {
            if (!(low < probe)) return 32;
            --probe;
            if (pairAt(t, static_cast<size_t>(probe)) == kSpace) {
                at = 2 * probe;
                break;
            }
        }
    }
    if (pairAt(t, static_cast<size_t>(at / 2 - 1)) == kSpace) {
        do at -= 2;
        while (pairAt(t, static_cast<size_t>(at / 2 - 1)) == kSpace);
    }
    do removePair(t, static_cast<size_t>(at));
    while (pairAt(t, static_cast<size_t>(at / 2)) == kSpace);
    return at;
}

// HDD OSD 0x24A4D0: the pairs as ASCII through the table; nullopt for a pair the table lacks.
std::optional<std::string> fold(const std::vector<uint8_t>& t, size_t from, size_t count) {
    std::string out;
    for (size_t i = from; i + 1 < std::min(t.size(), from + count); i += 2) {
        const uint16_t code = static_cast<uint16_t>((t[i] << 8) | t[i + 1]);
        const auto it = std::find(kFullWidth.begin(), kFullWidth.end(), code);
        if (it == kFullWidth.end() || code == 0) return std::nullopt;
        out.push_back(static_cast<char>(0x20 + (it - kFullWidth.begin())));
    }
    return out;
}

// HDD OSD 0x24A5F0: the two lines of the title; more than 16 characters on the second clears title and break.
std::optional<SaveTitle> breakTitle(const std::vector<uint8_t>& t, int32_t lineBreak) {
    const size_t lb = static_cast<size_t>(lineBreak);
    const std::optional<std::string> first = fold(t, 0, lb);
    const std::optional<std::string> second = lb < t.size() ? fold(t, lb, kSecondLineBytes) : std::optional<std::string>("");
    if (!first || !second) return std::nullopt;
    SaveTitle out;
    out.modelled = true;
    if (static_cast<int32_t>(first->size()) > kMaxLineChars || static_cast<int32_t>(second->size()) > kMaxLineChars) return out;
    out.text = *first + *second;
    out.lineBreak = static_cast<int32_t>(first->size());
    return out;
}

int32_t le32(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<int32_t>(uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24);
}

enum class IconCheck { Valid, Invalid, Undecided };

// HDD OSD 0x23E488: the icon file header.
IconCheck checkIcon(const std::vector<uint8_t>& b) {
    const int64_t size = static_cast<int64_t>(b.size());
    if (size < 20 || b[0] != 0 || b[1] != 0 || b[2] != 1 || b[3] != 0) return IconCheck::Invalid;
    const int32_t shapes = le32(b, 4);
    const int32_t vertices = le32(b, 0x10);
    if (shapes >= 9 || vertices >= 0x709) return IconCheck::Invalid;
    const int64_t stride = int64_t(vertices) * (8 * int64_t(shapes) + 16);
    if (size < stride + 0x14 + 0x14) return IconCheck::Undecided;
    const int32_t frames = le32(b, static_cast<size_t>(stride + 0x14 + 0x10));
    if (frames >= 9) return IconCheck::Invalid;
    int64_t at = stride + 0x14 + 0x14;
    int64_t end = stride + 0x28;
    for (int32_t i = 0; i < frames; ++i) {
        if (at + 8 > size) return IconCheck::Undecided;
        const int32_t keys = le32(b, static_cast<size_t>(at + 4));
        if (keys >= 11) return IconCheck::Invalid;
        at += int64_t(keys) * 8 + 8;
        end += int64_t(keys) * 8 + 8;
    }
    if ((le32(b, 8) & 0xc) == 0xc) return IconCheck::Undecided;
    return size >= end ? IconCheck::Valid : IconCheck::Invalid;
}

bool systemData(const std::string& name) {
    return name.size() == 13 && name[0] == 'B' && (name[1] == 'I' || name[1] == 'E' || name[1] == 'A') && name.compare(2, 11, "DATA-SYSTEM") == 0;
}

// HDD OSD 0x25A1A8: flags, group, length and lines of a record.
void setup(SaveRecord& r, int32_t infoHalf4, int32_t infoHalf470) {
    r.length = static_cast<int32_t>(r.title.size());
    r.lines = (r.lineBreak == 0 || r.lineBreak >= r.length) ? 1 : 2;
    r.flags = 0x24;
    if (infoHalf470 == 1) r.flags |= 0x800;
    if (r.kind == kSaveKindError || (r.entry.mode & 8) != 0) r.flags |= 0x80;
    if (r.kind == kSaveKindError) {
        r.group = 7;
        return;
    }
    switch (infoHalf4) {
    case 0: r.group = 1; break;
    case 1: r.group = 4; break;
    case 3: r.group = 2; break;
    case 4: r.group = 3; break;
    case 5: r.group = 5; break;
    default: r.group = 6; break;
    }
}

SaveRecord errorRecord(SaveRecord r, int32_t infoHalf470) {
    r.modelled = true;
    r.kind = kSaveKindError;
    r.messageId = kCorruptedDataId;
    r.picture = kErrorPicture;
    r.lineBreak = 0;
    setup(r, 0, infoHalf470);
    return r;
}

}

// HDD OSD 0x23C718, state 2: the entries sceMcGetDir left, at most 0x400 - recCount, in card order.
std::vector<SaveEntry> getDirEntries(const std::vector<SaveEntry>& card, int32_t recCount) {
    const int32_t limit = std::max(kSaveListLimit - recCount, 0);
    std::vector<SaveEntry> out;
    for (size_t i = 0; i < card.size() && static_cast<int32_t>(i) < limit; ++i) {
        SaveEntry e = card[i];
        e.name = e.name.substr(0, std::min(e.name.find('\0'), size_t(32)));
        out.push_back(std::move(e));
    }
    return out;
}

// HDD OSD 0x24A860: 1 when the first modify date is older than the second.
bool saveOlder(const SaveEntry& a, const SaveEntry& b) {
    const SaveStamp& x = a.modified;
    const SaveStamp& y = b.modified;
    if (x.year < y.year) return true;
    if (x.year != y.year) return false;
    if (x.month < y.month) return true;
    if (x.month != y.month) return false;
    const auto stamp = [](const SaveStamp& s) { return uint32_t(s.sec) + uint32_t(s.day) * 86400u + uint32_t(s.hour) * 3600u + uint32_t(s.min) * 60u; };
    return stamp(x) <= stamp(y);
}

// HDD OSD 0x24A960: the exchange sort of the index list; a tie exchanges.
std::vector<uint16_t> sortedOrder(const std::vector<SaveEntry>& entries) {
    const size_t n = entries.size();
    std::vector<uint16_t> list(n);
    for (size_t i = 0; i < n; ++i) list[i] = static_cast<uint16_t>(i);
    for (size_t i = 0; i + 1 < n; ++i)
        for (size_t j = i + 1; j < n; ++j)
            if (saveOlder(entries[list[i]], entries[list[j]])) std::swap(list[i], list[j]);
    return list;
}

// HDD OSD 0x24AA80 and 0x24B4DC..0x24B548: the kept entries in sorted order, the list count and the window.
SaveList listSaves(const std::vector<SaveEntry>& card, int32_t recCount, int32_t first) {
    const std::vector<SaveEntry> entries = getDirEntries(card, recCount);
    SaveList out;
    for (const uint16_t index : sortedOrder(entries)) {
        const SaveEntry& e = entries[index];
        if (e.name == "." || e.name == "..") continue;
        out.kept.push_back(e);
    }
    out.listCount = static_cast<int32_t>(out.kept.size()) + recCount;
    out.window = std::min(out.listCount, first + kSaveWindow);
    return out;
}

// HDD OSD 0x24AD88 after 0x24A0C0: the break the icon.sys names, or the automatic one, and the two lines.
SaveTitle saveTitle(const std::vector<uint8_t>& iconSys) {
    SaveTitle none;
    if (iconSys.size() < kTitleAt + kTitleBytes) return none;
    const std::vector<uint8_t> title(iconSys.begin() + kTitleAt, iconSys.begin() + kTitleAt + kTitleBytes);
    if (title[0] == 0) {
        none.modelled = true;
        return none;
    }
    const Pairs pairs = readPairs(title);
    if (!pairs.modelled) return none;
    const uint32_t named = pairs.zeroed ? 0u : uint32_t(iconSys[6]) | uint32_t(iconSys[7]) << 8;
    if (named >= 0x8000) return none;
    std::vector<uint8_t> t = pairs.bytes;
    int32_t lineBreak;
    if (named != 0 && (named & 1) == 0 && named < 33) lineBreak = static_cast<int32_t>(named);
    else lineBreak = autoBreak(t);
    if (lineBreak == 0) {
        none.modelled = true;
        return none;
    }
    const std::optional<SaveTitle> broken = breakTitle(t, lineBreak);
    return broken ? *broken : none;
}

// HDD OSD 0x24ABE8, 0x23F4B8, 0x23E768 and 0x24AD88 for a card slot of type 2.
SaveRecord makeRecord(const SaveEntry& entry, const SaveFileReader& files) {
    SaveRecord r;
    r.entry = entry;
    r.path = "/" + entry.name;
    if (entry.mode & kModeLocked) return errorRecord(std::move(r), 0);
    if (!(entry.mode & kModeDirectory) || systemData(entry.name) || entry.name.compare(0, 2, "BI") == 0) return r;
    const std::optional<std::vector<uint8_t>> sys = files ? files(entry.name, "icon.sys") : std::nullopt;
    if (!sys) return r;
    const std::vector<uint8_t>& b = *sys;
    if (b.size() < kIconSysMinimum || std::memcmp(b.data(), "PS2D", 4) != 0) return errorRecord(std::move(r), 0);
    for (const size_t field : kNameFields)
        if (b[field] == 0) return errorRecord(std::move(r), 0);
    const int32_t half4 = static_cast<int16_t>(b[4] | b[5] << 8);
    const int32_t half470 = static_cast<int16_t>(b[14] | b[15] << 8);
    size_t nameEnd = 0;
    while (nameEnd < kIconNameBytes && b[kNameFields[0] + nameEnd] != 0) ++nameEnd;
    const std::string iconName(reinterpret_cast<const char*>(b.data() + kNameFields[0]), nameEnd);
    const std::optional<std::vector<uint8_t>> icon = files(entry.name, iconName);
    if (!icon) return r;
    const IconCheck check = checkIcon(*icon);
    if (check == IconCheck::Undecided) return r;
    if (check == IconCheck::Invalid) return errorRecord(std::move(r), half470);
    const SaveTitle title = saveTitle(b);
    if (!title.modelled) return r;
    r.modelled = true;
    r.iconName = iconName;
    r.kind = kSaveKindSave;
    r.title = title.text;
    r.lineBreak = title.lineBreak;
    r.transparency = static_cast<int16_t>(b[12] | b[13] << 8);
    for (size_t i = 0; i < r.background.size(); ++i) r.background[i] = le32(b, kBackgroundAt + 4 * i);
    setup(r, half4, half470);
    return r;
}

std::vector<SaveRecord> makeRecords(const SaveList& list, int32_t first, const SaveFileReader& files) {
    std::vector<SaveRecord> out;
    for (int32_t i = std::max(first, 0); i < list.window; ++i) out.push_back(makeRecord(list.kept[static_cast<size_t>(i)], files));
    return out;
}

void applyMessage(SaveRecord& record, const std::string& message) {
    record.title = message;
    record.length = static_cast<int32_t>(message.size());
    record.lines = (record.lineBreak == 0 || record.lineBreak >= record.length) ? 1 : 2;
}

}
