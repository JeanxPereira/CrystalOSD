#pragma once
#include <array>
#include <string_view>
#include <vector>

#include "Assets/Bytes.hpp"
#include "Assets/Resources.hpp"

namespace assets {

struct BrowserTextureInfo {
    std::string_view name;
    int32_t index;
    uint32_t width, height;
};

inline constexpr std::array<BrowserTextureInfo, 8> kBrowserTextures{{
    {"TEXBNAV1", 0, 64, 64}, {"TEXBNAV2", 1, 64, 64}, {"TEXBARRW", 2, 64, 64}, {"TEXBBTTN", 3, 64, 64},
    {"TEXBCPAR", 4, 64, 64}, {"TEXBCDPB", 5, 64, 128}, {"TEXBOVAL", 6, 64, 64}, {"TEXBICHI", 7, 64, 64},
}};

constexpr uint32_t kBrowserTextureHeader = 0x14;

size_t browserTextureSize(const BrowserTextureInfo& info);
Bytes convertBrowserTexture(View raw, const BrowserTextureInfo& info);
std::vector<Asset> decodeBrowserTextures(View container, uint32_t source);

}
