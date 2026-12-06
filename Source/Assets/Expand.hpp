#pragma once
#include "Assets/Bytes.hpp"

namespace assets {

// The OSD's Expand: {u32 size, then blocks of a big-endian flag word and 30 literal or match items}.
struct Expanded {
    uint32_t size = 0;
    Bytes out;
    size_t produced = 0;
    size_t consumed = 0;
};
// Refuses a stream that announces more than `maxSize` bytes, or more than its remaining bytes could give.
Expanded expand(View source, size_t at = 0, size_t maxSize = size_t(1) << 24);

}
