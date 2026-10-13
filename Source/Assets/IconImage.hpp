#pragma once
#include <array>
#include <string_view>

#include "Assets/Ico.hpp"

namespace assets {

// browser_icon_indices (HDD OSD 1.10U 0x002BD180): member k is the file ICOB<name k>.
inline constexpr std::array<std::string_view, 16> kIconNames{"DISC", "CDDA", "PS1M", "PS2M", "PKST", "PS1D", "PS2D", "DVDD",
                                                              "YSYS", "FSCE", "FNOR", "FBRK", "QUES", "FHDD", "FDIR", "FFIL"};

struct IconImage {
    std::array<Ico, 16> icons;
    const Ico& named(std::string_view name) const;
};

// `container` is the decrypted ICOIMAGE ROMDIR. Throws naming the member that is missing or fails.
IconImage decodeIconImage(View container);

}
