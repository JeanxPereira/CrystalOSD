#include "Scene/Browser/Flare.hpp"

#include <stdexcept>

#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Opening/Vu0.hpp"

namespace scene::browser {

namespace {

constexpr uint32_t kFactor = 0x36fdf0;
constexpr uint32_t kStep = 0x36fdf4;
constexpr uint32_t kSize = 0x36fdf8;
constexpr uint32_t kLimit = 0x36fdbc;
constexpr uint32_t kFocusStep = 0x36fe00;
constexpr uint32_t kAngleStep = 0x36fe6c;
constexpr uint32_t kRootAngle = 0x36fe84;
constexpr uint32_t kRootY = 0x36feb0;
constexpr uint32_t kBlendTable = 0x2bcfc0;

constexpr int32_t kEaseColour = 24;
constexpr int32_t kEaseRamp = 44;
constexpr int32_t kColourStep = 2;
constexpr int32_t kAppearMax = 94;
constexpr int32_t kWrap = 30, kWrapPal = 25;
constexpr int32_t kPageInFull = 26, kPageInFullPal = 21;
constexpr int32_t kPageInRamp = 13, kPageInRampPal = 10;
constexpr int32_t kRampDivide = 60, kRampDividePal = 50;
constexpr int32_t kAppearRamp = 16, kAppearRampPal = 14;
constexpr float kAppearStep = 0.0625f;
constexpr float kRowX = -106.0f, kRowY = -58.0f, kRowYAspect = -12.0f, kRowZ = 400.0f;
constexpr float kRowAmplitude = 240.0f, kRowBase = 928.0f;
constexpr float kGridAmplitude = 288.0f, kGridBase = 1088.0f;
constexpr float kOpenSize = 576.0f;
constexpr float kFocusSize = 384.0f;
constexpr float kCell = 24.0f;
constexpr int32_t kTargetGrid = 118, kTargetFocus = 108, kTargetAlpha = 128;
constexpr std::array<int32_t, 4> kOpenColour{0x30, 0x62, 0x80, 0x3c};
constexpr uint32_t kSpriteZ = 7;
constexpr float kSpriteLimit = 4096.0f;
constexpr float kSubpixel = 16.0f;
constexpr float kTexelMax = 63.0f;
constexpr float kGsOrigin = 2048.0f;
constexpr int32_t kSheetFirst = 0, kSheetSecond = 1;

template <class A>
float whole(int32_t v) { return A::cut(static_cast<double>(v)); }

// HDD OSD 0x24DA40: the target less the remaining (n - 1) / n of the distance, every operation single.
template <class A>
float ease(int32_t n, float current, float target) {
    return A::sub(target, A::div(A::mul(A::sub(target, current), whole<A>(n - 1)), whole<A>(n)));
}

// HDD OSD 0x24DBD8: one signed component a step toward its target.
int32_t stepTo(int32_t current, int32_t target, int32_t step) {
    if (current < target) return current + step < target ? current + step : target;
    return current - step < target ? target : current - step;
}

int32_t pageInFull(bool pal) { return pal ? kPageInFullPal : kPageInFull; }

}

FlareConstants FlareConstants::load(const ProgramImage& program) {
    FlareConstants c;
    c.step = program.single(kStep);
    c.size = program.single(kSize);
    c.factor = program.single(kFactor);
    c.limit = program.single(kLimit);
    c.focusStep = program.single(kFocusStep);
    c.angleStep = program.single(kAngleStep);
    c.rootAngle = program.single(kRootAngle);
    c.rootY = program.single(kRootY);
    for (uint32_t k = 0; k < 4; ++k) c.blend[k] = program.integer(kBlendTable + 8u * k);
    TransitionConstants& t = c.transition;
    t.leaveScale = program.single(0x36fe34);
    t.slideAngle = program.single(0x36fe3c);
    t.lift = program.single(0x36fe40);
    t.leftTurn = {program.single(0x36fe44), program.single(0x36fe48)};
    t.rightTurn = {program.single(0x36fe4c), program.single(0x36fe50)};
    t.returnRest = {program.single(0x36fe54), program.single(0x36fe58)};
    t.returnSpin = program.single(0x36fe5c);
    t.returnLeftX = program.single(0x36fe60);
    t.returnRight = {program.single(0x36fe64), program.single(0x36fe68)};
    t.entryAngle = program.single(0x36fe84);
    t.entryY = program.single(0x36fe8c);
    t.itemAngle = program.single(0x36fea4);
    return c;
}

// HDD OSD 0x259A6C: the slide word times 24 over 16 (times 0.0625; PAL over 14), as the float the cell arithmetic adds.
template <class A>
float Flare<A>::slideFloat(int32_t slide, bool pal) {
    const float cells = A::mul(whole<A>(slide), kCell);
    return pal ? A::div(cells, whole<A>(kAppearRampPal)) : A::mul(cells, kAppearStep);
}

// HDD OSD 0x250628: the open state, mode 2, the colour 0x30 0x62 0x80 0x3C, 576.0 for E8 and EC, the step and size words for
// D8, DC, F0 and F4; 0x2505A0 puts the position at the device row.
template <class A>
Flare<A>::Flare(const FlareConstants& constants, bool aspectOne) : m_constants(constants), m_aspectOne(aspectOne) {
    m_s.mode = kFlareDeviceRow;
    resetPosition();
    m_s.colour = kOpenColour;
    m_s.target = kOpenColour;
    m_s.d8 = m_s.dc = constants.step;
    m_s.e8 = m_s.ec = kOpenSize;
    m_s.f0 = m_s.f4 = constants.size;
}

// HDD OSD 0x2505A0: (-106, -58 + (aspect 1 ? -12 : 0), 400, 1).
template <class A>
void Flare<A>::resetPosition() {
    m_s.position = {kRowX, A::add(m_aspectOne ? kRowYAspect : 0.0f, kRowY), kRowZ, 1.0f};
}

// HDD OSD 0x257FD0 and 0x002551B0: the page matrix, TransMatrix(RotMatrix(unit, (angle, 0, 0)), (0, y, depth)).
template <class A>
Mat4 Flare<A>::pageMatrix(const FlareConstants& constants, float depth) {
    using V = opening::Vu0<A>;
    return V::transMatrix(V::rotMatrix(V::unitMatrix(), {constants.rootAngle, 0.0f, 0.0f, 1.0f}), {0.0f, constants.rootY, depth, 1.0f});
}

// HDD OSD 0x250768, modes 0 and 2 (mode 1 and mode 3, the hand-off to a program, are not set by any Browser navigation): the
// colour targets, the F4 target 0, mode 2 from the grid moves the position through the page matrix and zeroes D8 and sets DC
// and EC; the mode word is the new mode and the m counter 0.
template <class A>
void Flare<A>::pageChange(int32_t mode, const Mat4& page) {
    if (mode == kFlareGrid) {
        m_s.target = {kTargetGrid, kTargetGrid, kTargetGrid, kTargetAlpha};
        m_s.f4 = 0.0f;
    } else if (mode == kFlareDeviceRow) {
        if (m_s.mode == kFlareGrid) {
            m_s.d8 = 0.0f;
            m_s.position = opening::Vu0<A>::apply(page, m_s.position);
        }
        m_s.target = {kTargetFocus, kTargetFocus, kTargetFocus, kTargetAlpha};
        m_s.dc = m_constants.focusStep;
        m_s.ec = kFocusSize;
        m_s.f4 = 0.0f;
    } else {
        throw std::runtime_error("browser flare: page change mode " + std::to_string(mode) + " is not set by any navigation");
    }
    m_s.mode = mode;
    m_s.m = 0;
}

// HDD OSD 0x2555F8: the page's setup, mode 0, then, for a page with no items, the byte 0x370761 := 1, mode 2 and the
// device-row position.
template <class A>
void Flare<A>::enterPage(const Mat4& page, bool empty) {
    pageChange(kFlareGrid, page);
    m_s.emptyPage = empty;
    if (!empty) return;
    pageChange(kFlareDeviceRow, page);
    resetPosition();
}

// HDD OSD 0x250980: mode 0 with the byte 0x370761 set takes the page change to mode 2 and, unless the page-in is full, the
// position reset; the m counter 0 stays 0, the wrap value (30, PAL 25) goes to 0 and any other value adds 1; E4 counts to 94.
template <class A>
void Flare<A>::counter(const FlareView& view) {
    if (m_s.mode == kFlareGrid && m_s.emptyPage) {
        pageChange(kFlareDeviceRow, m_s.page);
        if (view.pageIn != pageInFull(view.pal)) resetPosition();
    }
    const int32_t wrap = view.pal ? kWrapPal : kWrap;
    if (m_s.m != 0) m_s.m = m_s.m == wrap ? 0 : m_s.m + 1;
    m_s.appear = m_s.appear + 1 < kAppearMax + 1 ? m_s.appear + 1 : kAppearMax;
}

// HDD OSD 0x250A40: byte 0x3706D4 := 1, prev := cur, the counter, the three eases (24, 44, 44 frames), the colour step of 2,
// then the device row for mode 2 and the grid otherwise (mode 3, the program hand-off, is not modelled).
template <class A>
void Flare<A>::tick(const FlareView& view, const FlareGrid& grid) {
    m_s.drawing = true;
    m_s.previous = m_s.current;
    m_s.page = grid.page;
    counter(view);
    m_s.d8 = ease<A>(kEaseColour, m_s.d8, m_s.dc);
    m_s.e8 = ease<A>(kEaseRamp, m_s.e8, m_s.ec);
    m_s.f0 = ease<A>(kEaseRamp, m_s.f0, m_s.f4);
    for (size_t k = 0; k < 4; ++k) m_s.colour[k] = stepTo(m_s.colour[k], m_s.target[k], kColourStep);
    if (m_s.mode == kFlareDeviceRow) deviceRow(view);
    else gridPosition(view, grid);
}

// HDD OSD 0x24FF74: the page-in ramp on E8, (page-in - c) / c with c 13 (PAL 10), E8 * 0 when the quotient is negative.
template <class A>
void Flare<A>::pageInRamp(const FlareView& view) {
    const int32_t c = view.pal ? kPageInRampPal : kPageInRamp;
    const float q = A::div(whole<A>(view.pageIn - c), whole<A>(c));
    m_s.e8 = q < 0.0f ? A::mul(m_s.e8, 0.0f) : A::mul(m_s.e8, q);
}

// HDD OSD 0x24FEB0: the position (-106, -58 + (aspect 1 ? -12 : 0), 400, 1), EC = cvt.w.s(sinf(angle) * 240) + 928, the
// page-in ramp below the full page-in and, with m not zero and E4 at 94, E8 * (n - m) / n and, when F4 is above 0,
// F0 = (n - m) / d * the factor (n 30, d 60; PAL 25, 50); cur := the position.
template <class A>
void Flare<A>::deviceRow(const FlareView& view) {
    resetPosition();
    m_s.ec = A::add(whole<A>(A::toInt(A::mul(A::sinf(m_s.angle), kRowAmplitude))), kRowBase);
    if (view.pageIn < pageInFull(view.pal)) {
        pageInRamp(view);
    } else if (m_s.m != 0 && m_s.appear >= kAppearMax) {
        const int32_t n = view.pal ? kWrapPal : kWrap;
        const float q = A::div(whole<A>(n - m_s.m), whole<A>(n));
        m_s.e8 = q < 0.0f ? A::mul(m_s.e8, 0.0f) : A::mul(m_s.e8, q);
        if (m_s.f4 > 0.0f) {
            const float q2 = A::div(whole<A>(n - m_s.m), whole<A>(view.pal ? kRampDividePal : kRampDivide));
            m_s.f0 = q2 < 0.0f ? 0.0f : A::mul(q2, m_constants.factor);
        }
    }
    m_s.current = m_s.position;
}

// HDD OSD 0x2501B8: with the slide word 0 the cursor item's vector when its flag has bit 4 and its index (the cursor,
// negated) is below the page count, else the clear path (byte 0x3706D4 := 0, E8 and EC kept). With the slide word set the
// cell (x = ((-f0 + 3) + 12) + rem * 24, y likewise, plus the slide float on the last row), z and w of the old position.
// cur = ApplyMatrix(page matrix, position); EC = cvt.w.s(sinf(angle) * 288) + 1088; E8 by the item's appear counter below
// 16 (PAL 14), else the page-in ramp, else, with m not zero, E8 * (m - 1) / n.
template <class A>
void Flare<A>::gridPosition(const FlareView& view, const FlareGrid& grid) {
    Vec4 position;
    if (grid.slide == 0) {
        const bool cleared = !grid.flagged || !(-grid.cursor < grid.count);
        if (cleared) {
            m_s.drawing = false;
            return;
        }
        position = grid.item;
    } else {
        const int32_t d = grid.cursor - grid.first;
        const int32_t rem = d % grid.cols;
        const int32_t quo = (d - rem) / grid.cols;
        const float x = A::add(A::add(A::add(-grid.f0, 3.0f), 12.0f), A::mul(whole<A>(rem), kCell));
        float y = A::add(A::add(A::add(-grid.f4, 2.0f), 12.0f), A::mul(whole<A>(quo), kCell));
        if (d < (grid.rows - 1) * grid.cols && !(grid.cursor + grid.cols < grid.count)) y = A::add(y, grid.slideFloat);
        position = {x, y, m_s.position[2], m_s.position[3]};
    }
    m_s.position = position;
    m_s.current = opening::Vu0<A>::apply(grid.page, position);
    m_s.ec = A::add(whole<A>(A::toInt(A::mul(A::sinf(m_s.angle), kGridAmplitude))), kGridBase);
    const int32_t ramp = view.pal ? kAppearRampPal : kAppearRamp;
    if (grid.appear < ramp) {
        const float q = view.pal ? A::div(whole<A>(grid.appear), whole<A>(kAppearRampPal)) : A::mul(whole<A>(grid.appear), kAppearStep);
        m_s.e8 = q < 0.0f ? A::mul(m_s.e8, 0.0f) : A::mul(m_s.e8, q);
    } else if (view.pageIn < pageInFull(view.pal)) {
        pageInRamp(view);
    } else if (m_s.m != 0) {
        const int32_t n = view.pal ? kWrapPal : kWrap;
        const float q = A::div(whole<A>(m_s.m - 1), whole<A>(n));
        m_s.e8 = q < 0.0f ? A::mul(m_s.e8, 0.0f) : A::mul(m_s.e8, q);
    }
}

// HDD OSD 0x253488: the angle 0x370850 := the wrap of (angle + 0x36FE6C) (0x24DFC8), once a frame.
template <class A>
void Flare<A>::advanceAngle() {
    m_s.angle = IconDraw<A>::wrapAngle(A::add(m_s.angle, m_constants.angleStep));
}

// HDD OSD 0x250B00: with the byte set, TEST ZTE ALWAYS, ALPHA from the blend table row 0 (Cs * As + Cd), CLAMP 5; v =
// ApplyMatrix(VP, cur), divided by w; unless 0 < z < the limit, 0 < x < 4096 and 0 < y < 4096, X and Y = trunc(16 * x), the
// additive sprites TEXBNAV1 of size F0 (when above 0) and TEXBNAV2 of size E8, corners X -+ size and Y -+ size * 0.5, UV 0 and
// 0x3F0, the colour words as RGBA, z 7.
template <class A>
void Flare<A>::draw(Frame& frame, const Mat4& viewProjection) const {
    if (!m_s.drawing) return;
    const std::array<int32_t, 4>& b = m_constants.blend;
    if (!(b[0] == 0 && b[1] == 2 && b[2] == 0 && b[3] == 1)) throw std::runtime_error("browser flare: the blend table row 0 is not additive");
    const Vec4 v = opening::Vu0<A>::apply(viewProjection, m_s.current);
    const float r = A::div(1.0f, v[3]);
    const float sx = A::mul(v[0], r), sy = A::mul(v[1], r), sz = A::mul(v[2], r);
    if (sz <= 0.0f || m_constants.limit <= sz || sx <= 0.0f || kSpriteLimit <= sx || sy <= 0.0f || kSpriteLimit <= sy) return;
    const float X = whole<A>(A::toInt(A::mul(sx, kSubpixel))), Y = whole<A>(A::toInt(A::mul(sy, kSubpixel)));
    const float offsetX = kGsOrigin - static_cast<float>(frame.width) / 2.0f;
    const float offsetY = kGsOrigin - static_cast<float>(frame.height) / 2.0f;
    const auto word = [](int32_t c) { return static_cast<uint8_t>(c & 0xff); };
    const auto sprite = [&](int32_t sheet, float size) {
        Material m;
        m.source = SourceKind::Texture;
        m.texture = sheet;
        m.sampling = Sampling::Clamp;
        m.bilinear = true;
        m.blend = BlendOp::Add;
        Pass pass;
        pass.name = "browser flare";
        pass.topology = PassTopology::Sprites;
        pass.material = m;
        pass.halfLine = true;
        const float x0 = whole<A>(A::toInt(A::sub(X, size))), x1 = whole<A>(A::toInt(A::add(X, size)));
        const float y0 = whole<A>(A::toInt(A::sub(Y, A::mul(size, 0.5f)))), y1 = whole<A>(A::toInt(A::add(Y, A::mul(size, 0.5f))));
        const uint8_t cr = word(m_s.colour[0]), cg = word(m_s.colour[1]), cb = word(m_s.colour[2]), ca = word(m_s.colour[3]);
        pass.vertices.push_back({x0 / kSubpixel - offsetX, y0 / kSubpixel - offsetY, kSpriteZ, 0.0f, 0.0f, 1.0f, cr, cg, cb, ca});
        pass.vertices.push_back({x1 / kSubpixel - offsetX, y1 / kSubpixel - offsetY, kSpriteZ, kTexelMax, kTexelMax, 1.0f, cr, cg, cb, ca});
        frame.passes.push_back(std::move(pass));
    };
    if (0.0f < m_s.f0) sprite(kSheetFirst, m_s.f0);
    if (0.0f < m_s.e8) sprite(kSheetSecond, m_s.e8);
}

#ifndef SCENE_NATIVE_ONLY
template class Flare<EeArithmetic>;
#endif
template class Flare<NativeArithmetic>;

}
