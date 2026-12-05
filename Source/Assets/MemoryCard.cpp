#include "Assets/MemoryCard.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <set>
#include <stdexcept>

namespace assets {

namespace {

constexpr size_t PageData = 512;
constexpr size_t PageRaw = 528;
constexpr std::string_view Magic = "Sony PS2 Memory Card Format ";
constexpr uint32_t FatLast = 0xFFFFFFFFu;
constexpr uint32_t FatNext = 0x80000000u;
constexpr uint16_t ModeExists = 0x8000;
constexpr uint16_t ModeDirectory = 0x0020;
constexpr uint32_t FatFree = 0x7FFFFFFFu;
constexpr size_t ClusterData = 1024;
constexpr size_t RawSpare = 16;
constexpr size_t EntryName = 0x40;

struct Located {
    uint32_t first = 0;
    uint32_t count = 0;
    std::optional<size_t> entry;
};

void setError(std::string* error, const char* text) {
    if (error) *error = text;
}

CardStamp stampAt(View e, size_t at) {
    return {e[at + 1], e[at + 2], e[at + 3], e[at + 4], e[at + 5], le16(e, at + 6)};
}

std::string nameAt(View e) {
    size_t end = 0x40;
    while (end < 0x60 && e[end] != 0) ++end;
    return std::string(reinterpret_cast<const char*>(e.data() + 0x40), end - 0x40);
}

uint8_t parityOf(uint32_t v) {
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return v & 1;
}

uint8_t columnMask(uint8_t b) {
    const auto bit = [b](int n) { return (b >> n) & 1; };
    const int c0 = bit(1) ^ bit(3) ^ bit(5) ^ bit(7);
    const int c1 = bit(0) ^ bit(2) ^ bit(4) ^ bit(6);
    const int c2 = bit(2) ^ bit(3) ^ bit(6) ^ bit(7);
    const int c3 = bit(0) ^ bit(1) ^ bit(4) ^ bit(5);
    const int c4 = bit(4) ^ bit(5) ^ bit(6) ^ bit(7);
    const int c5 = bit(0) ^ bit(1) ^ bit(2) ^ bit(3);
    return uint8_t(c1 | (c3 << 1) | (c5 << 2) | (c0 << 4) | (c2 << 5) | (c4 << 6));
}

// tools/mc/ecc.mjs: per 128-byte chunk a column parity and two line parities, started at 0x77, 0x7F, 0x7F.
std::array<uint8_t, 12> eccOf(const uint8_t* page) {
    std::array<uint8_t, 12> out{};
    for (size_t chunk = 0; chunk < 4; ++chunk) {
        uint8_t column = 0x77, line0 = 0x7F, line1 = 0x7F;
        for (size_t i = 0; i < 128; ++i) {
            const uint8_t b = page[chunk * 128 + i];
            column ^= columnMask(b);
            if (parityOf(b)) {
                line0 ^= uint8_t(~i & 0x7F);
                line1 ^= uint8_t(i);
            }
        }
        out[chunk * 3] = column;
        out[chunk * 3 + 1] = line0 & 0x7F;
        out[chunk * 3 + 2] = line1;
    }
    return out;
}

void putStamp(Bytes& e, size_t at, const CardStamp& t) {
    e[at] = 0;
    e[at + 1] = t.sec;
    e[at + 2] = t.min;
    e[at + 3] = t.hour;
    e[at + 4] = t.day;
    e[at + 5] = t.month;
    e[at + 6] = uint8_t(t.year);
    e[at + 7] = uint8_t(t.year >> 8);
}

void putLe32(Bytes& e, size_t at, uint32_t v) {
    for (size_t i = 0; i < 4; ++i) e[at + i] = uint8_t(v >> (8 * i));
}

}

std::optional<MemoryCard> MemoryCard::open(const std::filesystem::path& path, std::string* error) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        setError(error, "cannot read the card file");
        return std::nullopt;
    }
    if (size != PlainSize && size != RawSize) {
        setError(error, "card file size is neither 8388608 nor 8650752 bytes");
        return std::nullopt;
    }
    try {
        const Bytes image = assets::readFile(path);
        std::optional<MemoryCard> card = fromImage(image, error);
        if (card) {
            card->path_ = path;
            if (image.size() == RawSize) card->raw_ = image;
        }
        return card;
    } catch (const std::exception&) {
        setError(error, "cannot read the card file");
        return std::nullopt;
    }
}

std::optional<MemoryCard> MemoryCard::fromImage(View image, std::string* error) {
    if (image.size() != PlainSize && image.size() != RawSize) {
        setError(error, "card image size is neither 8388608 nor 8650752 bytes");
        return std::nullopt;
    }
    MemoryCard card;
    if (image.size() == PlainSize) {
        card.pages_.assign(image.begin(), image.end());
    } else {
        card.pages_.resize(PlainSize);
        for (size_t p = 0; p < PlainSize / PageData; ++p) std::memcpy(card.pages_.data() + p * PageData, image.data() + p * PageRaw, PageData);
    }
    std::string reason;
    try {
        if (!card.parse(reason)) {
            setError(error, reason.c_str());
            return std::nullopt;
        }
    } catch (const std::exception&) {
        setError(error, "card image is malformed");
        return std::nullopt;
    }
    return card;
}

View MemoryCard::cluster(uint32_t index) const {
    const size_t at = size_t(index) * pagesPerCluster_ * PageData;
    return View(pages_).subspan(at, size_t(pagesPerCluster_) * PageData);
}

bool MemoryCard::parse(std::string& error) {
    const View d = View(pages_).first(PageData);
    if (std::memcmp(d.data(), Magic.data(), Magic.size()) != 0) {
        info_.state = CardInfo::Unformatted;
        return true;
    }
    const uint16_t pageLen = le16(d, 0x28);
    pagesPerCluster_ = le16(d, 0x2A);
    clusters_ = le32(d, 0x30);
    allocOffset_ = le32(d, 0x34);
    allocEnd_ = le32(d, 0x38);
    rootCluster_ = le32(d, 0x3C);
    const uint64_t totalPages = pages_.size() / PageData;
    if (pageLen != PageData || pagesPerCluster_ != 2) {
        error = "superblock page geometry is unsupported";
        return false;
    }
    if (clusters_ == 0 || uint64_t(clusters_) * pagesPerCluster_ > totalPages) {
        error = "superblock cluster count does not fit the image";
        return false;
    }
    if (allocOffset_ >= clusters_ || allocEnd_ > clusters_ - allocOffset_ || rootCluster_ >= allocEnd_) {
        error = "superblock allocation range is invalid";
        return false;
    }

    const uint32_t perCluster = pagesPerCluster_ * PageData / 4;
    fat_.clear();
    fatClusters_.clear();
    for (size_t i = 0; i < 32; ++i) {
        const uint32_t ifc = le32(d, 0x50 + 4 * i);
        if (ifc == FatLast || ifc == 0) continue;
        if (ifc >= clusters_) {
            error = "indirect FAT cluster out of range";
            return false;
        }
        const View table = cluster(ifc);
        for (uint32_t j = 0; j < perCluster; ++j) {
            const uint32_t fatCluster = le32(table, j * 4);
            if (fatCluster == FatLast) continue;
            if (fatCluster >= clusters_) {
                error = "FAT cluster out of range";
                return false;
            }
            fatClusters_.push_back(fatCluster);
            const View bytes = cluster(fatCluster);
            for (uint32_t k = 0; k < perCluster; ++k) fat_.push_back(le32(bytes, k * 4));
        }
    }
    if (fat_.size() < allocEnd_) {
        error = "FAT is shorter than the allocation range";
        return false;
    }

    library_ = le32(d, 0x170);
    info_.state = CardInfo::Formatted;
    info_.clusterBytes = pagesPerCluster_ * uint32_t(PageData);
    refreshInfo();
    return true;
}

void MemoryCard::refreshInfo() {
    uint32_t free = 0;
    uint32_t used = 0;
    for (uint32_t c = 0; c < allocEnd_; ++c) {
        if (fat_[c] & FatNext) ++used;
        else ++free;
    }
    const uint32_t shown = library_ > used ? library_ - used : 0;
    info_.freeClusters = free;
    info_.freeKb = free * info_.clusterBytes / 1024;
    info_.displayKb = shown > 2 ? shown - 2 : 0;
    info_.rootEntries = le32(cluster(allocOffset_ + rootCluster_), 4);
}

uint32_t MemoryCard::freeClusterCount() const {
    uint32_t free = 0;
    for (uint32_t c = 0; c < allocEnd_; ++c)
        if (!(fat_[c] & FatNext)) ++free;
    return free;
}

std::vector<uint32_t> MemoryCard::chainOf(uint32_t first) const {
    std::vector<uint32_t> out;
    std::set<uint32_t> seen;
    uint32_t current = first;
    while (current < allocEnd_ && seen.insert(current).second) {
        out.push_back(current);
        const uint32_t next = fat_[current];
        if (!(next & FatNext) || next == FatLast) break;
        current = next & 0x7FFFFFFFu;
    }
    return out;
}

Bytes MemoryCard::directoryBytes(uint32_t first) const {
    Bytes bytes;
    for (const uint32_t c : chainOf(first)) {
        const View v = cluster(allocOffset_ + c);
        bytes.insert(bytes.end(), v.begin(), v.end());
    }
    return bytes;
}

bool MemoryCard::findDirectory(std::string_view path, uint32_t& first, uint32_t& count) const {
    first = rootCluster_;
    count = info_.rootEntries;
    size_t at = 0;
    while (at < path.size()) {
        if (path[at] == '/') {
            ++at;
            continue;
        }
        size_t end = path.find('/', at);
        if (end == std::string_view::npos) end = path.size();
        const std::string_view part = path.substr(at, end - at);
        at = end;
        const Bytes bytes = directoryBytes(first);
        bool found = false;
        for (uint32_t i = 0; i < count && (size_t(i) + 1) * PageData <= bytes.size(); ++i) {
            const View e = View(bytes).subspan(size_t(i) * PageData, PageData);
            const uint16_t mode = le16(e, 0);
            if (!(mode & ModeExists) || !(mode & ModeDirectory) || nameAt(e) != part) continue;
            first = le32(e, 0x10);
            count = le32(e, 4);
            found = true;
            break;
        }
        if (!found || first >= allocEnd_) return false;
    }
    return true;
}

std::vector<DirEntry> MemoryCard::readDir(std::string_view path) const {
    if (info_.state != CardInfo::Formatted) return {};
    try {
        uint32_t first = 0;
        uint32_t count = 0;
        if (!findDirectory(path, first, count)) return {};
        const Bytes bytes = directoryBytes(first);
        std::vector<DirEntry> out;
        for (uint32_t i = 0; i < count && (size_t(i) + 1) * PageData <= bytes.size(); ++i) {
            const View e = View(bytes).subspan(size_t(i) * PageData, PageData);
            const uint16_t mode = le16(e, 0);
            if (!(mode & ModeExists)) continue;
            DirEntry entry;
            entry.name = nameAt(e);
            entry.mode = mode;
            entry.length = le32(e, 4);
            entry.directory = (mode & ModeDirectory) != 0;
            entry.created = stampAt(e, 8);
            entry.modified = stampAt(e, 0x18);
            out.push_back(std::move(entry));
        }
        return out;
    } catch (const std::exception&) {
        return {};
    }
}

std::optional<Bytes> MemoryCard::readFile(std::string_view directory, std::string_view name) const {
    if (info_.state != CardInfo::Formatted) return std::nullopt;
    try {
        uint32_t first = 0;
        uint32_t count = 0;
        if (!findDirectory(directory, first, count)) return std::nullopt;
        const Bytes bytes = directoryBytes(first);
        for (uint32_t i = 0; i < count && (size_t(i) + 1) * PageData <= bytes.size(); ++i) {
            const View e = View(bytes).subspan(size_t(i) * PageData, PageData);
            const uint16_t mode = le16(e, 0);
            if (!(mode & ModeExists) || (mode & ModeDirectory) || nameAt(e) != name) continue;
            const uint32_t length = le32(e, 4);
            const uint32_t start = le32(e, 0x10);
            if (start >= allocEnd_) return std::nullopt;
            Bytes data = directoryBytes(start);
            if (data.size() < length) return std::nullopt;
            data.resize(length);
            return data;
        }
        return std::nullopt;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}


void MemoryCard::writeCluster(uint32_t absolute, View bytes) {
    const size_t at = size_t(absolute) * pagesPerCluster_ * PageData;
    std::memcpy(pages_.data() + at, bytes.data(), bytes.size());
    for (uint32_t p = 0; p < pagesPerCluster_; ++p) dirty_.insert(absolute * pagesPerCluster_ + p);
}

void MemoryCard::setFat(uint32_t index, uint32_t value) {
    fat_[index] = value;
    const uint32_t perCluster = pagesPerCluster_ * PageData / 4;
    const uint32_t absolute = fatClusters_.at(index / perCluster);
    const size_t at = size_t(absolute) * pagesPerCluster_ * PageData + size_t(index % perCluster) * 4;
    for (size_t i = 0; i < 4; ++i) pages_[at + i] = uint8_t(value >> (8 * i));
    dirty_.insert(uint32_t(at / PageData));
}

std::optional<uint32_t> MemoryCard::allocate() {
    for (uint32_t c = 1; c < allocEnd_; ++c) {
        if (fat_[c] & FatNext) continue;
        setFat(c, FatLast);
        return c;
    }
    return std::nullopt;
}

void MemoryCard::freeChain(uint32_t first) {
    for (const uint32_t c : chainOf(first)) setFat(c, FatFree);
}

void MemoryCard::setChain(uint32_t first, const Bytes& bytes) {
    const size_t wanted = std::max<size_t>(1, (bytes.size() + ClusterData - 1) / ClusterData);
    std::vector<uint32_t> chain = chainOf(first);
    while (chain.size() < wanted) {
        const std::optional<uint32_t> next = allocate();
        if (!next) throw std::runtime_error("card full");
        setFat(chain.back(), FatNext | *next);
        chain.push_back(*next);
    }
    if (chain.size() > wanted) {
        setFat(chain[wanted - 1], FatLast);
        for (size_t i = wanted; i < chain.size(); ++i) setFat(chain[i], FatFree);
        chain.resize(wanted);
    }
    Bytes part(ClusterData);
    for (size_t i = 0; i < chain.size(); ++i) {
        std::fill(part.begin(), part.end(), uint8_t(0));
        if (i * ClusterData < bytes.size()) std::memcpy(part.data(), bytes.data() + i * ClusterData, std::min(ClusterData, bytes.size() - i * ClusterData));
        writeCluster(allocOffset_ + chain[i], part);
    }
}

std::optional<uint32_t> MemoryCard::writeData(View data) {
    const std::optional<uint32_t> first = allocate();
    if (!first) return std::nullopt;
    setChain(*first, Bytes(data.begin(), data.end()));
    return first;
}

std::optional<size_t> MemoryCard::findEntry(const Bytes& bytes, uint32_t count, std::string_view name) const {
    for (uint32_t i = 0; i < count && (size_t(i) + 1) * PageData <= bytes.size(); ++i) {
        const View e = View(bytes).subspan(size_t(i) * PageData, PageData);
        if ((le16(e, 0) & ModeExists) && nameAt(e) == name) return i;
    }
    return std::nullopt;
}

bool MemoryCard::hasDirectory(std::string_view name) const {
    if (info_.state != CardInfo::Formatted) return false;
    uint32_t first = 0, count = 0;
    return findDirectory(std::string("/") + std::string(name), first, count);
}

namespace {

Located locate(std::string_view path, uint32_t rootFirst, uint32_t rootCount, const Bytes& root, bool& found) {
    Located out;
    out.first = rootFirst;
    out.count = rootCount;
    found = true;
    while (!path.empty() && path.front() == '/') path.remove_prefix(1);
    if (path.empty()) return out;
    for (uint32_t i = 0; i < rootCount && (size_t(i) + 1) * PageData <= root.size(); ++i) {
        const View e = View(root).subspan(size_t(i) * PageData, PageData);
        const uint16_t mode = le16(e, 0);
        if (!(mode & ModeExists) || !(mode & ModeDirectory) || nameAt(e) != path) continue;
        out.first = le32(e, 0x10);
        out.count = le32(e, 4);
        out.entry = i;
        return out;
    }
    found = false;
    return out;
}

}

// A directory's entry count lives in its own "." entry and in its entry of the parent: the same word.
bool MemoryCard::makeDirectory(std::string_view name, const DirEntry& like, std::string* error) {
    try {
        if (info_.state != CardInfo::Formatted) throw std::runtime_error("card is not formatted");
        if (hasDirectory(name)) throw std::runtime_error("a save of that name exists");
        Bytes root = directoryBytes(rootCluster_);
        const uint32_t count = info_.rootEntries;
        const std::optional<uint32_t> first = allocate();
        if (!first) throw std::runtime_error("card full");
        Bytes dot(PageData), parent(PageData);
        putLe32(dot, 0, 0);
        dot[0] = uint8_t(like.mode);
        dot[1] = uint8_t(like.mode >> 8);
        putLe32(dot, 4, 2);
        putStamp(dot, 8, like.created);
        putLe32(dot, 0x10, rootCluster_);
        putLe32(dot, 0x14, count);
        putStamp(dot, 0x18, like.modified);
        dot[EntryName] = '.';
        parent[0] = 0x26;
        parent[1] = 0xA4;
        putStamp(parent, 8, like.created);
        putStamp(parent, 0x18, like.modified);
        parent[EntryName] = '.';
        parent[EntryName + 1] = '.';
        Bytes dir(dot);
        dir.insert(dir.end(), parent.begin(), parent.end());
        setChain(*first, dir);
        Bytes entry(dot);
        putLe32(entry, 0x10, *first);
        putLe32(entry, 0x14, 0);
        std::fill(entry.begin() + EntryName, entry.end(), uint8_t(0));
        std::memcpy(entry.data() + EntryName, name.data(), std::min<size_t>(name.size(), 32));
        root.resize(std::max(root.size(), size_t(count + 1) * PageData));
        std::memcpy(root.data() + size_t(count) * PageData, entry.data(), PageData);
        putLe32(root, 4, count + 1);
        root.resize(size_t(count + 1) * PageData);
        setChain(rootCluster_, root);
        refreshInfo();
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

bool MemoryCard::writeFile(std::string_view directory, std::string_view name, View data, const DirEntry& like, std::string* error) {
    try {
        if (info_.state != CardInfo::Formatted) throw std::runtime_error("card is not formatted");
        const Bytes root = directoryBytes(rootCluster_);
        bool found = false;
        const Located dir = locate(directory, rootCluster_, info_.rootEntries, root, found);
        if (!found || !dir.entry) throw std::runtime_error("no such directory");
        Bytes bytes = directoryBytes(dir.first);
        if (findEntry(bytes, dir.count, name)) throw std::runtime_error("a file of that name exists");
        const std::optional<uint32_t> first = writeData(data);
        if (!first) throw std::runtime_error("card full");
        Bytes entry(PageData);
        entry[0] = uint8_t(like.mode);
        entry[1] = uint8_t(like.mode >> 8);
        putLe32(entry, 4, uint32_t(data.size()));
        putStamp(entry, 8, like.created);
        putLe32(entry, 0x10, *first);
        putStamp(entry, 0x18, like.modified);
        std::memcpy(entry.data() + EntryName, name.data(), std::min<size_t>(name.size(), 32));
        bytes.resize(size_t(dir.count + 1) * PageData);
        std::memcpy(bytes.data() + size_t(dir.count) * PageData, entry.data(), PageData);
        putLe32(bytes, 4, dir.count + 1);
        setChain(dir.first, bytes);
        Bytes rootBytes = root;
        putLe32(rootBytes, *dir.entry * PageData + 4, dir.count + 1);
        setChain(rootCluster_, rootBytes);
        refreshInfo();
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

// The entries after the removed one move down a place; a moved directory's "." entry names its place in the parent.
bool MemoryCard::removeFile(std::string_view directory, std::string_view name, std::string* error) {
    try {
        if (info_.state != CardInfo::Formatted) throw std::runtime_error("card is not formatted");
        Bytes root = directoryBytes(rootCluster_);
        bool found = false;
        const Located dir = locate(directory, rootCluster_, info_.rootEntries, root, found);
        if (!found || !dir.entry) throw std::runtime_error("no such directory");
        Bytes bytes = directoryBytes(dir.first);
        const std::optional<size_t> at = findEntry(bytes, dir.count, name);
        if (!at) throw std::runtime_error("no such file");
        const View e = View(bytes).subspan(*at * PageData, PageData);
        if (le16(e, 0) & ModeDirectory) throw std::runtime_error("not a file");
        freeChain(le32(e, 0x10));
        bytes.erase(bytes.begin() + std::ptrdiff_t(*at * PageData), bytes.begin() + std::ptrdiff_t((*at + 1) * PageData));
        bytes.resize(size_t(dir.count - 1) * PageData);
        putLe32(bytes, 4, dir.count - 1);
        setChain(dir.first, bytes);
        putLe32(root, *dir.entry * PageData + 4, dir.count - 1);
        setChain(rootCluster_, root);
        refreshInfo();
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

bool MemoryCard::removeDirectory(std::string_view name, std::string* error) {
    try {
        if (info_.state != CardInfo::Formatted) throw std::runtime_error("card is not formatted");
        Bytes root = directoryBytes(rootCluster_);
        bool found = false;
        const Located dir = locate(name, rootCluster_, info_.rootEntries, root, found);
        if (!found || !dir.entry) throw std::runtime_error("no such directory");
        if (dir.count > 2) throw std::runtime_error("directory is not empty");
        freeChain(dir.first);
        const uint32_t count = info_.rootEntries;
        root.erase(root.begin() + std::ptrdiff_t(*dir.entry * PageData), root.begin() + std::ptrdiff_t((*dir.entry + 1) * PageData));
        root.resize(size_t(count - 1) * PageData);
        putLe32(root, 4, count - 1);
        for (size_t i = *dir.entry; i < count - 1; ++i) {
            const View e = View(root).subspan(i * PageData, PageData);
            if (!(le16(e, 0) & ModeExists) || !(le16(e, 0) & ModeDirectory)) continue;
            const uint32_t first = le32(e, 0x10);
            if (first >= allocEnd_) continue;
            Bytes dot = directoryBytes(first);
            if (dot.size() < PageData) continue;
            putLe32(dot, 0x14, uint32_t(i));
            setChain(first, dot);
        }
        setChain(rootCluster_, root);
        refreshInfo();
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

bool MemoryCard::copySave(const MemoryCard& from, std::string_view name, std::string* error) {
    try {
        if (info_.state != CardInfo::Formatted || from.info_.state != CardInfo::Formatted) throw std::runtime_error("card is not formatted");
        if (hasDirectory(name)) throw std::runtime_error("a save of that name exists");
        const std::string path = "/" + std::string(name);
        const std::vector<DirEntry> source = from.readDir(path);
        std::optional<DirEntry> head;
        for (const DirEntry& e : from.readDir("/"))
            if (e.name == name && e.directory) head = e;
        if (!head) throw std::runtime_error("no such save");
        uint32_t needed = 3;
        for (const DirEntry& e : source) {
            if (e.directory) continue;
            needed += std::max<uint32_t>(1, (e.length + ClusterData - 1) / ClusterData);
        }
        if (freeClusterCount() < needed + uint32_t(source.size() / 2)) throw std::runtime_error("not enough free space");
        if (!makeDirectory(name, *head, error)) return false;
        for (const DirEntry& e : source) {
            if (e.name == "." || e.name == "..") continue;
            if (e.directory) throw std::runtime_error("a nested directory is not supported");
            const std::optional<Bytes> data = from.readFile(path, e.name);
            if (!data) throw std::runtime_error("cannot read a file of the save");
            if (!writeFile(path, e.name, *data, e, error)) return false;
        }
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

bool MemoryCard::removeSave(std::string_view name, std::string* error) {
    const std::string path = "/" + std::string(name);
    for (const DirEntry& e : readDir(path)) {
        if (e.name == "." || e.name == "..") continue;
        if (!removeFile(path, e.name, error)) return false;
    }
    return removeDirectory(name, error);
}

bool MemoryCard::save(std::string* error) {
    if (path_.empty()) {
        setError(error, "the card has no file");
        return false;
    }
    return saveAs(path_, error);
}

bool MemoryCard::saveAs(const std::filesystem::path& path, std::string* error) {
    try {
        const bool raw = !raw_.empty();
        const auto patch = [&](uint32_t p) {
            std::memcpy(raw_.data() + size_t(p) * (PageData + RawSpare), pages_.data() + size_t(p) * PageData, PageData);
            const std::array<uint8_t, 12> ecc = eccOf(pages_.data() + size_t(p) * PageData);
            std::memcpy(raw_.data() + size_t(p) * (PageData + RawSpare) + PageData, ecc.data(), ecc.size());
        };
        if (raw)
            for (const uint32_t p : dirty_) patch(p);
        const size_t stride = raw ? PageData + RawSpare : PageData;
        const uint8_t* base = raw ? raw_.data() : pages_.data();
        std::error_code ec;
        const bool inPlace = path == path_ && std::filesystem::exists(path, ec);
        std::fstream file(path, inPlace ? std::ios::in | std::ios::out | std::ios::binary : std::ios::out | std::ios::binary | std::ios::trunc);
        if (!file) throw std::runtime_error("cannot write the card file");
        if (inPlace) {
            for (const uint32_t p : dirty_) {
                file.seekp(std::streamoff(p) * std::streamoff(stride));
                file.write(reinterpret_cast<const char*>(base + size_t(p) * stride), std::streamsize(stride));
            }
        } else {
            file.write(reinterpret_cast<const char*>(base), std::streamsize(raw ? raw_.size() : pages_.size()));
        }
        file.flush();
        if (!file) throw std::runtime_error("cannot write the card file");
        dirty_.clear();
        return true;
    } catch (const std::exception& e) {
        setError(error, e.what());
        return false;
    }
}

}
