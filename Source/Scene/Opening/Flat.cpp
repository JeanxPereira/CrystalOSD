#include "Scene/Opening/Flat.hpp"

#include <optional>


namespace scene::opening {

namespace {

constexpr int32_t kHeight = 224;
constexpr uint32_t kFarthest = 0xffffff;
constexpr float kPixel = 0.0625f;

// The texture colour at 0x00365118 and the bars' colour at 0x00365128
constexpr uint8_t kTextureColour = 0x80;
constexpr uint8_t kBarColour[4] = {255, 255, 255, 128};
// 0x00370030: the view-screen shape (ax, ay) the bars' height comes from
constexpr uint32_t kShapeX = 0x3f800000, kShapeY = 0x3eea4e16;
// D_00365158's NTSC rectangles (x, y, w, h) and D_003653A8's source rectangle
constexpr int32_t kLogoPlace[2][4] = {{120, 105, 256, 16}, {326, 105, 256, 16}};
constexpr int32_t kLogoSource[4] = {0, 1, 256, 30};

Vertex corner(float x, float y, uint32_t z, float u, float v, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Vertex vertex;
    vertex.x = x;
    vertex.y = y;
    vertex.z = z;
    vertex.u = u;
    vertex.v = v;
    vertex.q = 1.0f;
    vertex.r = r;
    vertex.g = g;
    vertex.b = b;
    vertex.a = a;
    return vertex;
}

// pktSetTexRect (0x0021B7A0): half a texel in at the first corner, half a pixel in at the second.
void texturedSprite(DrawList& out, const int32_t (&place)[4], const int32_t (&source)[4], uint32_t z, uint8_t grey, uint8_t alpha) {
    out.sprite(corner(static_cast<float>(place[0]), static_cast<float>(place[1]), z, static_cast<float>(source[0]) + 0.5f, static_cast<float>(source[1]) + 0.5f, grey, grey, grey, alpha),
               corner(static_cast<float>(place[0] + place[2]) - 0.5f, static_cast<float>(place[1] + place[3]) - 0.5f, z, static_cast<float>(source[0] + source[2]),
                      static_cast<float>(source[1] + source[3]), grey, grey, grey, alpha));
}

// pktSetFlatRect: the second corner one sixteenth in.
void flatSprite(DrawList& out, const int32_t (&rect)[4], const uint8_t (&colour)[4], uint32_t z) {
    out.sprite(corner(static_cast<float>(rect[0]), static_cast<float>(rect[1]), z, 0, 0, colour[0], colour[1], colour[2], colour[3]),
               corner(static_cast<float>(rect[0] + rect[2]) - kPixel, static_cast<float>(rect[1] + rect[3]) - kPixel, z, 0, 0, colour[0], colour[1], colour[2], colour[3]));
}

Material fromTarget(TargetName target, bool colourOnly) {
    Material m;
    m.source = SourceKind::Target;
    m.sourceTarget = target;
    m.colourOnly = colourOnly;
    m.coordinates = CoordinateKind::Texel;
    m.sampling = Sampling::Repeat;
    m.bilinear = true;
    m.depthTest = DepthTest::GreaterEqual;
    m.depthWrite = false;
    return m;
}

void begin(DrawList& out, const char* name, TargetName target, const Material& material, std::optional<std::array<int32_t, 4>> scissor = std::nullopt,
           Anchor anchor = Anchor::Frame) {
    out.cut();
    out.state({name, target, PassTopology::Sprites, material, false, scissor, anchor});
}

}

// The black fill that opens every frame in the dump (measured, writer not read; two sprites; one in the first frame after a cold boot (opening-full counter 1; a saved-state run has no dump frame for its first call)); OpeningProcess's own SCISSOR_1 write (vif1SetSCISSOR_1 with 1, 1, W - 2, H - 2) is the ghost's Pass::scissor
void Flat::scissor(const FlatInputs& in, DrawList& out) {
    Material m;
    m.depthTest = DepthTest::Always;
    m.depthWrite = true;
    begin(out, "scissor", TargetName::Display, m);
    for (int i = 0; i < in.fillSprites; ++i) out.sprite(corner(0, 0, 0, 0, 0, 0, 0, 0, 0), corner(static_cast<float>(in.width), static_cast<float>(kHeight), 0, 0, 0, 0, 0, 0, 0));
}

void Flat::scissor(DrawList& out, int32_t width) {
    FlatInputs in;
    in.width = width;
    scissor(in, out);
}

void Flat::ghost(const FlatInputs& in, DrawList& out) {
    Material m = fromTarget(TargetName::Store, true);
    m.blend = BlendOp::FixedOver;
    m.blendConstant = 0x50;
    m.depthTest = DepthTest::Always;
    begin(out, "ghost", TargetName::Display, m, processScissor(in.width));
    const int32_t place[4] = {0, 0, in.width, kHeight}, source[4] = {0, 0, in.width >> 1, kHeight};
    texturedSprite(out, place, source, kFarthest, 0x80, 0x80);
}

void Flat::copyToStore(const FlatInputs& in, DrawList& out) {
    begin(out, "copy", TargetName::Store, fromTarget(TargetName::Display, false));
    const int32_t place[4] = {0, 0, in.width >> 1, kHeight}, source[4] = {0, 0, in.width, kHeight};
    texturedSprite(out, place, source, kFarthest, kTextureColour, kTextureColour);
}

void Flat::blur(const FlatInputs& in, DrawList& out) {
    const int32_t n = in.blurLevel;
    const int32_t full[4] = {0, 0, in.width, kHeight};
    for (int32_t i = 0; i < n; ++i) {
        const int32_t shrink = i * (n - 1);
        const int32_t small[4] = {0, 0, ((in.width * 7) >> 3) - 1 - shrink, ((kHeight * 7) >> 3) - 1 - shrink};
        begin(out, "blur into extra", TargetName::Extra, fromTarget(TargetName::Display, false));
        texturedSprite(out, small, full, kFarthest, kTextureColour, kTextureColour);
        begin(out, "blur back", TargetName::Display, fromTarget(TargetName::Extra, false));
        texturedSprite(out, full, small, kFarthest, kTextureColour, kTextureColour);
    }
}

void Flat::fade(const FlatInputs& in, DrawList& out) {
    Material m;
    m.blend = BlendOp::AlphaOver;
    m.depthTest = DepthTest::Always;
    m.depthWrite = false;
    begin(out, "fade", TargetName::Display, m);
    const uint8_t alpha = static_cast<uint8_t>(in.fadeAlpha >= 0 && in.fadeAlpha < 0x81 ? in.fadeAlpha : 0x80);
    const int32_t rect[4] = {0, 0, in.width, kHeight};
    const uint8_t colour[4] = {0, 0, 0, alpha};
    flatSprite(out, rect, colour, kFarthest);
}

void Flat::logo(const FlatInputs& in, DrawList& out) {
    Material m;
    m.source = SourceKind::Texture;
    m.texture = 0;
    m.coordinates = CoordinateKind::Texel;
    m.sampling = Sampling::Repeat;
    m.bilinear = true;
    m.blend = BlendOp::AlphaOver;
    m.depthTest = DepthTest::GreaterEqual;
    m.depthWrite = false;
    m.blendConstant = static_cast<uint8_t>(in.logoAlpha);
    begin(out, "logo", TargetName::Display, m, std::nullopt, Anchor::Centre);
    const uint8_t alpha = static_cast<uint8_t>(in.logoAlpha);
    texturedSprite(out, kLogoPlace[0], kLogoSource, 0xfffffe, 0x80, alpha);
    const int32_t lower[4] = {kLogoSource[0], kLogoSource[1] + 0x20, kLogoSource[2], kLogoSource[3]};
    texturedSprite(out, kLogoPlace[1], lower, 0xfffffe, 0x80, alpha);
}

void Flat::bars(const FlatInputs& in, DrawList& out) {
    Material m;
    m.blend = BlendOp::SubtractFixed;
    m.blendConstant = 0x80;
    m.depthTest = DepthTest::Always;
    m.depthWrite = false;
    begin(out, "bars", TargetName::Display, m);
    const int32_t open = pictureHeight(in.width), bar = barRows(in.width);
    if (bar <= 0) return;
    const int32_t above[4] = {0, 0, in.width, bar}, below[4] = {0, bar + open, in.width, bar};
    flatSprite(out, above, kBarColour, kFarthest);
    flatSprite(out, below, kBarColour, kFarthest);
}

int32_t Flat::pictureHeight(int32_t width) {
    const float scaled = static_cast<float>(width * 9);
    return toInt(scaled * asFloat(kShapeY) / (asFloat(kShapeX) * 16.0f));
}

int32_t Flat::barRows(int32_t width) {
    const int32_t x = kHeight - pictureHeight(width) + 1;
    return (x + static_cast<int32_t>(static_cast<uint32_t>(x) >> 31)) >> 1;
}


}
