#pragma once
#include <cstdint>

#include "Scene/Math/Numeric.hpp"
#include "Scene/DrawList.hpp"

namespace scene::opening {

// The arguments of one module frame's flat draws: the page drawn follows the counter's parity (func_0021CF38: odd is page 0),
// `fadeAlpha` the argument func_0021D848 receives (it caps it at
// 0x80), `blurLevel` func_0021D3D0's trip count.
struct FlatInputs {
    int32_t counter = 0;
    int32_t width = kLayoutWidth;
    int32_t logoAlpha = 0, fadeAlpha = 0, blurLevel = 0;
    int32_t fillSprites = 2;
};

// A call adds the passes of its packets that draw: the `Framebuffer` clear sprites land outside the scissor and are not here.
// OpeningProcess's SCISSOR_1 write (vif1SetSCISSOR_1 with 1, 1, W - 2, H - 2): the towers and the ghost are drawn under it.
constexpr std::array<int32_t, 4> processScissor(int32_t width) { return {1, 1, width - 2, 222}; }
constexpr std::array<int32_t, 4> kProcessScissor = processScissor(kLayoutWidth);

struct Flat {
    // The fill at the frame's start (OpeningProcess).
    static void scissor(const FlatInputs&, DrawList&);
    static void scissor(DrawList&, int32_t width = kLayoutWidth);
    // func_0021D140(1, 2, 0x50, 0xFFFFFF, 0x80): the store over the frame, FixedOver 0x50.
    static void ghost(const FlatInputs&, DrawList&);
    // func_0021CF38: the page just drawn at half width into the store.
    static void copyToStore(const FlatInputs&, DrawList&);
    // func_0021D3D0: `blurLevel` round trips through Extra, two passes each.
    static void blur(const FlatInputs&, DrawList&);
    // func_0021D848: the black rectangle with alpha capped at 0x80.
    static void fade(const FlatInputs&, DrawList&);
    // func_0021D990: texture 0, rows 1..30 and 33..62 as the NTSC rectangles 0 and 1.
    static void logo(const FlatInputs&, DrawList&);
    // func_0021D6C0: the letterbox bars, SubtractFixed 0x80.
    static void bars(const FlatInputs&, DrawList&);

    // The helpers' own arguments, for tests: the picture's height, a bar's rows.
    static int32_t pictureHeight(int32_t width = kLayoutWidth);
    static int32_t barRows(int32_t width = kLayoutWidth);
};


}
