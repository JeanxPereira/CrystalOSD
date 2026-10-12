#include "Assets/IconImage.hpp"

#include <stdexcept>
#include <string>

#include "Assets/Expand.hpp"
#include "Assets/Romdir.hpp"

namespace assets {

const Ico& IconImage::named(std::string_view name) const {
    for (size_t i = 0; i < kIconNames.size(); ++i)
        if (kIconNames[i] == name) return icons[i];
    throw std::runtime_error("no icon named " + std::string(name));
}

IconImage decodeIconImage(View container) {
    const int64_t start = romdirStart(container);
    if (start < 0) throw std::runtime_error("ICOIMAGE holds no ROMDIR");
    const auto entries = romdirEntries(container, size_t(start));
    IconImage image;
    for (size_t i = 0; i < kIconNames.size(); ++i) {
        const std::string name = "ICOB" + std::string(kIconNames[i]);
        if (!romdirFind(entries, name)) throw std::runtime_error("ICOIMAGE lacks " + name);
        try {
            const Expanded raw = expand(romdirMember(container, entries, name), 0, kIcoLimit);
            image.icons[i] = parseIco(View(raw.out).first(raw.size));
        } catch (const std::runtime_error& e) {
            throw std::runtime_error(name + ": " + e.what());
        }
    }
    return image;
}

}
