#include "Assets/MemoryCard.hpp"

#include <cstring>
#include <set>

namespace assets {

namespace {

constexpr size_t PageData = 512;
constexpr size_t PageRaw = 528;
constexpr std::string_view Magic = "Sony PS2 Memory Card Format ";
constexpr uint32_t FatLast = 0xFFFFFFFFu;
constexpr uint32_t FatNext = 0x80000000u;
constexpr uint16_t ModeExists = 0x8000;
constexpr uint16_t ModeDirectory = 0x0020;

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
        return fromImage(image, error);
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
            const View bytes = cluster(fatCluster);
            for (uint32_t k = 0; k < perCluster; ++k) fat_.push_back(le32(bytes, k * 4));
        }
    }
    if (fat_.size() < allocEnd_) {
        error = "FAT is shorter than the allocation range";
        return false;
    }

    uint32_t free = 0;
    uint32_t used = 0;
    for (uint32_t c = 0; c < allocEnd_; ++c) {
        if (fat_[c] & FatNext) ++used;
        else ++free;
    }
    const uint32_t library = le32(d, 0x170);
    const uint32_t shown = library > used ? library - used : 0;

    info_.state = CardInfo::Formatted;
    info_.clusterBytes = pagesPerCluster_ * uint32_t(PageData);
    info_.freeClusters = free;
    info_.freeKb = free * info_.clusterBytes / 1024;
    info_.displayKb = shown > 2 ? shown - 2 : 0;
    info_.rootEntries = le32(cluster(allocOffset_ + rootCluster_), 4);
    return true;
}

Bytes MemoryCard::directoryBytes(uint32_t first) const {
    Bytes bytes;
    std::set<uint32_t> seen;
    uint32_t current = first;
    while (current < allocEnd_ && seen.insert(current).second) {
        const View v = cluster(allocOffset_ + current);
        bytes.insert(bytes.end(), v.begin(), v.end());
        const uint32_t next = fat_[current];
        if (!(next & FatNext) || next == FatLast) break;
        current = next & 0x7FFFFFFFu;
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

}
