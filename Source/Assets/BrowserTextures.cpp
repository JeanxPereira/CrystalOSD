#include "Assets/BrowserTextures.hpp"

#include <stdexcept>
#include <string>

#include "Assets/Expand.hpp"
#include "Assets/Romdir.hpp"

namespace assets {

size_t browserTextureSize(const BrowserTextureInfo& info) { return kBrowserTextureHeader + size_t(info.width) * info.height * 4; }

Bytes convertBrowserTexture(View raw, const BrowserTextureInfo& info) {
    if (raw.size() < browserTextureSize(info)) throw std::runtime_error(std::string(info.name) + ": fewer bytes than its pixels need");
    return Bytes(raw.begin() + kBrowserTextureHeader, raw.begin() + static_cast<std::ptrdiff_t>(browserTextureSize(info)));
}

std::vector<Asset> decodeBrowserTextures(View container, uint32_t source) {
    const auto entries = romdirEntries(container, size_t(romdirStart(container)));
    std::vector<Asset> out;
    for (const BrowserTextureInfo& info : kBrowserTextures) {
        if (!romdirFind(entries, std::string(info.name))) continue;
        const size_t need = browserTextureSize(info);
        const Expanded raw = expand(romdirMember(container, entries, std::string(info.name)), 0, need + 4);
        if (raw.size < need || raw.size > need + 4) throw std::runtime_error(std::string(info.name) + ": " + std::to_string(raw.size) + " bytes, its sheet needs " + std::to_string(need));
        out.push_back({std::string(info.name), AssetKind::TextureRgba32, info.width, info.height, source, convertBrowserTexture(raw.out, info)});
    }
    return out;
}

}
