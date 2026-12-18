#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace scene {

// One clock frame as passes, in the OSD's order, with the state of each.
// RefractionSource is the OSD's work buffer 0, Work its work buffer 1. The opening adds Store (the half-width copy the
// ghost reads, GS 0x2300) and Extra (the buffer the cubes refract through, GS 0x1A40); there Work is unused.
enum class TargetName { Display, RefractionSource, Work, Store, Extra };
enum class PassTopology { Triangles, Lines, Sprites };

// The ALPHA values the clock sends: Add Cs*As + Cd; AlphaOver (Cs - Cd)*As + Cd; Subtract Cd - Cs*As;
// FixedOver (Cs - Cd)*constant + Cd; FixedAdd Cs*constant + Cd. As and the constant are over 128. The opening adds
// AddDestinationAlpha Cs*Ad + Cd and SubtractFixed Cd - Cs*constant.
enum class BlendOp { Opaque, Add, AlphaOver, Subtract, FixedOver, FixedAdd, AddDestinationAlpha, SubtractFixed };
enum class TextureSet { Clock, Opening, Browser };
enum class DepthTest { Always, GreaterEqual, Greater };
enum class SourceKind { None, Texture, Target };
enum class CoordinateKind { Texel, Projective };
enum class Sampling { Repeat, Clamp, ClampToRegion };

// x, y: pixels from the target's top-left corner, without the field's half line.
// z: the 24-bit depth the GS tests (greater is nearer).
// Texel coordinates: u, v in texels of the source, q = 1. Projective: u, v, q are S, T, Q (texel = u / q * size).
// r, g, b, a: the colour bytes. Textured, r / 128 multiplies the texel; untextured, r / 255 is the colour; a / 128 is the alpha.
struct Vertex {
    float x = 0, y = 0;
    uint32_t z = 0;
    float u = 0, v = 0, q = 1;
    uint8_t r = 0, g = 0, b = 0, a = 0;
    bool operator==(const Vertex&) const = default;
};

// `texture` is the clock's texture number (SourceKind::Texture); `sourceTarget` the target read (SourceKind::Target),
// as 24-bit colour when `colourOnly` (alpha 0x7f, 0 where the texel is black). `region`: min u, max u, min v,
// max v in texels (Sampling::ClampToRegion). `gouraud`: the colour is interpolated; otherwise each primitive's
// vertices already hold its last vertex's colour.
struct Material {
    SourceKind source = SourceKind::None;
    int32_t texture = 0;
    TargetName sourceTarget = TargetName::Display;
    bool colourOnly = false;
    CoordinateKind coordinates = CoordinateKind::Texel;
    Sampling sampling = Sampling::Repeat;
    std::array<int32_t, 4> region{};
    bool bilinear = false;
    BlendOp blend = BlendOp::Opaque;
    uint8_t blendConstant = 0;
    DepthTest depthTest = DepthTest::Always;
    bool depthWrite = true;
    bool gouraud = false;
    bool perPixelAlpha = false;
    int32_t vectorCode = 0;
    bool operator==(const Material&) const = default;
};

enum class MeshId : int32_t { Rod, Cube };
enum class MeshEmitter : int32_t { Refracted, Textured, Reflected, EdgeTint, Solid };

// A registered mesh drawn by the GPU: every face of `faces` and `mask` on the chosen side of the screen-space
// winding, six vertices a face. The vertex shader transforms the face and computes the emitter's coordinates and colour.
// The layout is the shader's: no padding.
struct MeshDraw {
    std::array<float, 16> modelView{};
    std::array<float, 16> screen{};
    float sx = 0, sy = 0, sz = 0, reserved0 = 0;
    float strength = 0, refraction = 0, cx = 0, cy = 0;
    float ds = 0, dt = 0, lift = 0, reserved1 = 0;
    int32_t r = 0, g = 0, b = 0, a = 0;
    int32_t faces = 0, mask = 0, nearSide = 0, emitter = 0;
    int32_t width = 0, height = 0, field = 0, extra = 0;
    int32_t number = 0, stepped = 0, depthStep = 0, mesh = 0;
    bool operator==(const MeshDraw&) const = default;
};

// Vertices as lists: 3 per triangle, 2 per line, 2 per sprite (opposite corners). `edgeSmoothing` is the
// OSD's AA1 (the edges' coverage becomes the alpha).
// `scissor`: x0, y0, x1, y1 inclusive when the pass is drawn under a scissor other than the whole picture.
// `mesh`: the pass has no vertices; the GPU draws a registered mesh from this record.
struct Pass {
    std::string name;
    TargetName target = TargetName::Display;
    PassTopology topology = PassTopology::Triangles;
    Material material;
    bool edgeSmoothing = false;
    std::vector<Vertex> vertices;
    std::optional<std::array<int32_t, 4>> scissor;
    std::optional<MeshDraw> mesh;
};

// The font library's glyph cache, sampled as texture kGlyphTexture. Cells of cellWidth x
// cellHeight, row by row across `width` texels, in a texture of 2^logWidth x 2^logHeight;
// cells[n] is the code whose picture cell n holds (0 for none).
constexpr int32_t kGlyphTexture = 10;
// The Browser's icon textures: slot n of the 44 icon slots is Browser texture kIconTextureBase + n (128 x 128).
constexpr int32_t kIconTextureBase = 100;
struct GlyphCache {
    int32_t cellWidth = 0, cellHeight = 0, width = 0, logWidth = 0, logHeight = 0;
    std::vector<int32_t> cells;
    bool operator==(const GlyphCache&) const = default;
};

// `glyphs`: the glyph cache the text's passes sample; `laterGlyphs`: the
// cache laid out again within the frame (a glyph of another font block), layout n sampled as kGlyphTexture + n.
constexpr int32_t kLayoutWidth = 640;
constexpr int32_t layoutLeft(int32_t width) { return (width - kLayoutWidth) / 2; }

// `left`: where the 640-wide layout starts inside the frame; not part of the scene's hash.
struct Frame {
    int32_t width = 640, height = 224;
    int32_t left = 0;
    std::vector<Pass> passes;
    GlyphCache glyphs;
    std::vector<GlyphCache> laterGlyphs;
    TextureSet textureSet = TextureSet::Clock;
    int32_t depthBits = 32;
};

}
