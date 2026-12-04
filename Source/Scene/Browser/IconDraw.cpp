#include "Scene/Browser/IconDraw.hpp"

#include <algorithm>

#include "Scene/Opening/Vu0.hpp"

namespace scene::browser {

namespace {

// HDD OSD 0x0036FDC0: the wrap's seven words (2 pi, 2 pi, 2 pi, pi, 2 pi, -pi, 2 pi).
const float kTwoPi = asFloat(0x40c90fdbu), kPi = asFloat(0x40490fdbu), kMinusPi = asFloat(0xc0490fdbu);
// HDD OSD 0x0036FEFC, 0x0036FF00, 0x0036FF04: drop 6.4, grow 1.1, pi / 8.
const float kDrop = asFloat(0x40cccccdu), kGrow = asFloat(0x3f8ccccdu), kEighth = asFloat(0x3ec90fdbu);
// HDD OSD 0x0036FD84, 0x0036FD88, 0x0036FD8C: the view-screen y scale (NTSC, PAL) and the far depth.
const float kYScaleNtsc = asFloat(0x3ef0a3d7u), kYScalePal = asFloat(0x3f0a5e35u), kDepth = asFloat(0x4b7fffffu);
constexpr float kS = 0.0078125f;
constexpr float kPosition = 0.0009765625f;
constexpr float kLarge = 40.0f;
// HDD OSD 0x0036FF10, 0x0036FEF4, 0x0036FEF8: the header pose pi / 4, the view's X -271 and the PAL factor 1.15.
const float kHeaderPose = asFloat(0x3f490fdbu), kHeaderX = asFloat(0xc3878000u), kHeaderPal = asFloat(0x3f933333u);
// HDD OSD 0x00259540 and 0x00258F38: the header's depth 400, the lift of its model 10 and the aspect step -14.
constexpr float kHeaderDepth = 400.0f, kHeaderLift = 10.0f, kHeaderAspect = -14.0f;

template <class A>
float intToFloat(int64_t v) { return A::cut(static_cast<double>(v)); }

template <class A>
float unsignedToFloat(uint32_t v) {
    if (v < 0x80000000u) return A::cut(static_cast<double>(v));
    const float half = A::cut(static_cast<double>((v >> 1) | (v & 1)));
    return A::add(half, half);
}

template <class A>
Vec4 normalise(const Vec4& v) {
    const float length = A::sqrt(A::add(A::add(A::mul(v[0], v[0]), A::mul(v[1], v[1])), A::mul(v[2], v[2])));
    const float q = A::div(1.0f, length);
    return {A::mul(v[0], q), A::mul(v[1], q), A::mul(v[2], q), 0.0f};
}

// sceVu0NormalLightMatrix: the three directions negated and normalised, as columns; the fourth column (0, 0, 0, 1).
template <class A>
Mat4 normalLight(const std::array<Vec4, 3>& lights) {
    Vec4 rows[4];
    for (int i = 0; i < 3; ++i) rows[i] = normalise<A>({A::mul(lights[i][0], -1.0f), A::mul(lights[i][1], -1.0f), A::mul(lights[i][2], -1.0f), A::mul(lights[i][3], -1.0f)});
    rows[3] = {0, 0, 0, 1};
    Mat4 out{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) out[r][c] = rows[c][r];
    return out;
}

template <class A>
float keyValue(const IconKeyTrack& track, float t) {
    const auto time = [&](size_t i) { return asFloat(track.keys[i][0]); };
    const auto value = [&](size_t i) { return asFloat(track.keys[i][1]); };
    if (track.keys.empty()) return 0.0f;
    if (t < time(0)) return value(0);
    const size_t last = track.keys.size() - 1;
    size_t a = 0;
    if (last > 0 && !(t <= time(1))) {
        for (a = 1; a < last; ++a)
            if (time(a) <= t && t <= time(a + 1)) break;
    }
    if (a == last) return value(last);
    const float s = A::div(A::sub(t, time(a)), A::sub(time(a + 1), time(a)));
    return A::add(A::mul(s, value(a + 1)), A::mul(A::sub(1.0f, s), value(a)));
}

}

// HDD OSD 0x0023FD40: a position in the 36-step cycle to a colour step.
int32_t iconLightStep(int32_t n) {
    const int32_t r = n % 36;
    if (r < 15) return 128 - (r * 128) / 15;
    if (r < 21) return 0;
    return ((r - 21) * 128) / 15;
}

// HDD OSD 0x0024F084: the counter + 1, stored as 0 when that is negative.
int64_t iconNextFrameCounter(int64_t counter) {
    const int64_t next = static_cast<int64_t>(static_cast<uint64_t>(counter) + 1u);
    return next >= 0 ? next : 0;
}

// HDD OSD 0x0024DFC8: bound tests against 2 pi, the multiple of the turn removed, then folded into [-pi, pi].
template <class A>
float IconDraw<A>::wrapAngle(float x) {
    const bool outside = 0.0f < x ? kTwoPi < x : kTwoPi < -x;
    float y = x;
    if (outside) y = A::sub(x, A::mul(intToFloat<A>(A::toInt(A::div(x, kTwoPi))), kTwoPi));
    if (kPi < y) return A::sub(y, kTwoPi);
    if (y < kMinusPi) return A::add(y, kTwoPi);
    return y;
}

// HDD OSD 0x00248BA0: the camera block's angles a, b, c give zd = (cos a sin b, sin a, cos a cos b) and yd = (sin c, cos c, 0);
// VP = MulMatrix(ViewScreenMatrix(distance, 1, yScale, 2048, 2048, 1, far, 1, 65536), CameraMatrix(position, zd, yd)).
template <class A>
Mat4 IconDraw<A>::viewProjection(const IconCamera& camera) {
    using V = opening::Vu0<A>;
    const float a = camera.angles[0], b = camera.angles[1], c = camera.angles[2];
    const Vec4 zd{A::mul(A::cosf(a), A::sinf(b)), A::sinf(a), A::mul(A::cosf(a), A::cosf(b)), 0.0f};
    const Vec4 yd{A::sinf(c), A::cosf(c), 0.0f, 0.0f};
    const Mat4 view = V::cameraMatrix(camera.position, zd, yd);
    const Mat4 screen = V::viewScreenMatrix(camera.distance, 1.0f, camera.pal ? kYScalePal : kYScaleNtsc, 2048.0f, 2048.0f, 1.0f, kDepth, 1.0f, 65536.0f);
    return V::mulMatrix(screen, view);
}

// HDD OSD 0x00259240 and 0x00258F38: R = the wrapped angles; modes 1 and 12 lower P.y by the drop, call the item lights and store the
// scale times the grow back; mode 0 turns R.y by pi / 8 where the caller asks; L = TransMatrix(RotMatrix(base, R), P) with rows 0..2
// scaled by scale * S (S = (128 - offset) * 2^-7 unless the state is 5, 0x00264498); W = MulMatrix(page matrix, L).
template <class A>
IconWorld IconDraw<A>::place(IconItem& item, const Mat4& page, float z, const IconGlobals& globals, const Mat4& base, bool spin) {
    using V = opening::Vu0<A>;
    IconWorld out;
    Vec4 angles{wrapAngle(item.angles[0]), wrapAngle(item.angles[1]), wrapAngle(item.angles[2]), 1.0f};
    Vec4 position{item.position[0], item.position[1], item.position[2], 1.0f};
    if (item.mode == kIconModeDrop || item.mode == kIconModeDropLarge) {
        position[1] = A::sub(position[1], kDrop);
        const bool indexed = (item.flags & kIconFlagLight) != 0 || static_cast<int32_t>(static_cast<uint32_t>(item.stamp) - static_cast<uint32_t>(globals.stampBase)) < globals.stampSpan || globals.pageState == 3;
        out.lightArgument = indexed ? static_cast<int32_t>(static_cast<uint32_t>(item.index) - 1u) : 23;
        angles[1] = wrapAngle(A::add(item.angles[1], 0.0f));
        item.scale = A::mul(item.scale, kGrow);
    } else if (spin && item.mode == kIconModeSpin) {
        angles[1] = wrapAngle(A::add(angles[1], kEighth));
    }
    const float s = globals.scaleState != 5 ? A::mul(intToFloat<A>(128 - globals.scaleOffset), kS) : 1.0f;
    const float scale = A::mul(item.scale, s);
    Mat4 local = V::transMatrix(V::rotMatrix(base, angles), position);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c) local[r][c] = A::mul(local[r][c], scale);
    out.local = local;
    out.angles = angles;
    out.position = position;
    out.scale = scale;
    out.world = V::mulMatrix(page, local);
    out.near = kLarge < z;
    return out;
}

template <class A>
IconWorld IconDraw<A>::itemWorld(IconItem& item, const IconRoot& root, const IconGlobals& globals) {
    return place(item, root.page, root.z, globals, opening::Vu0<A>::unitMatrix(), true);
}

// HDD OSD 0x00259540: only with flags & 4; the counter is min(c + 1, cap) unless flags & 8 (cap 16, PAL 14); R = (pi / 4, 0, 0),
// P = (0, 0, 400); the scale is s * (c * 0.0625) (PAL s * (c / 14)), skipped at the cap, s = (pageIn - K) / K while the page-in counter
// is below 26 (PAL 21) with a negative step, K 13 (PAL 10), and 0 for a negative quotient.
template <class A>
void IconDraw<A>::headerUpdate(IconItem& item, const IconHeaderPage& page) {
    if (!(item.flags & kIconFlagUpdate)) return;
    const int32_t cap = page.pal ? 14 : 16;
    if (!(item.flags & kIconFlagFrozen)) item.counter = std::min(item.counter + 1, cap);
    item.angles = {kHeaderPose, 0.0f, 0.0f};
    item.position = {0.0f, 0.0f, kHeaderDepth};
    float s = 1.0f;
    if (page.pageIn < (page.pal ? 21 : 26) && page.pageStep < 0) {
        const int32_t k = page.pal ? 10 : 13;
        const float q = A::div(intToFloat<A>(page.pageIn - k), intToFloat<A>(k));
        s = q < 0.0f ? A::mul(s, 0.0f) : A::mul(s, q);
    }
    if (item.counter != cap) {
        const float c = intToFloat<A>(item.counter);
        s = page.pal ? A::mul(s, A::div(c, 14.0f)) : A::mul(s, A::mul(c, 0.0625f));
    }
    item.scale = s;
}

// HDD OSD 0x00259754: the world code and the draw are skipped when the device is 10, the detail counter 30 (PAL 25), the view word 2
// and [0x00370460] is not the view word.
bool iconHeaderSkipped(const IconHeaderGate& gate) {
    return gate.device == 10 && gate.count == (gate.pal ? 25 : 30) && gate.view == 2 && gate.other != gate.view;
}

// HDD OSD 0x00366570: the jump table of modes 0 to 14, each target a lui of the mode's Y; any other mode takes the fallback block.
float iconHeaderY(int32_t mode) {
    switch (mode) {
    case 0: case 5: case 6: return -84.0f;
    case 2: case 3: return -81.0f;
    case 4: return -80.0f;
    case 13: return -77.0f;
    case 14: return -79.0f;
    default: return -70.0f;
    }
}

// HDD OSD 0x00258F38: W = MulMatrix(I, L) with L from the record on TransMatrix(I, (0, 10, 0)), no page matrix; the draw is wanted
// when 40.0 < root.z.
template <class A>
IconWorld IconDraw<A>::headerWorld(IconItem& item, float rootZ, const IconGlobals& globals) {
    using V = opening::Vu0<A>;
    return place(item, V::unitMatrix(), rootZ, globals, V::transMatrix(V::unitMatrix(), {0.0f, kHeaderLift, 0.0f, 1.0f}), false);
}

// HDD OSD 0x00258F38: T = (-271, Y', 400, 1) with Y' = Y - 14 for the aspect word 1, times 1.15 on PAL; VPp = MulMatrix(TransMatrix(I, T), VP).
template <class A>
Mat4 IconDraw<A>::headerView(int32_t mode, bool aspectOne, bool pal, const Mat4& vp) {
    using V = opening::Vu0<A>;
    const float shifted = A::add(iconHeaderY(mode), aspectOne ? kHeaderAspect : 0.0f);
    const float y = pal ? A::mul(shifted, kHeaderPal) : shifted;
    return V::mulMatrix(V::transMatrix(V::unitMatrix(), {kHeaderX, y, kHeaderDepth, 1.0f}), vp);
}

// HDD OSD 0x00256450: k = (a0 == 10); the directions, colours and ambient of row k; the ambient x, y, z through sub(a, 0).
template <class A>
IconLights IconDraw<A>::rowLights(int32_t a0, const IconLightTables& tables) {
    const int k = a0 == 10 ? 1 : 0;
    IconLights out;
    out.normal = normalLight<A>(tables.directions[k]);
    const Vec4& a = tables.ambient[k];
    out.colour = {tables.colours[k][0], tables.colours[k][1], tables.colours[k][2], Vec4{A::sub(a[0], 0.0f), A::sub(a[1], 0.0f), A::sub(a[2], 0.0f), a[3]}};
    return out;
}

// HDD OSD 0x00256520: slot = argument below 0x64 (unsigned) else 0; the ambient is (cycle(slot + 46), cycle(slot + 58),
// cycle(slot + 70)) * 2^-7 with w 1; the directions and colours are the second row's (0x002BD7E0, 0x002BD840).
template <class A>
IconLights IconDraw<A>::itemLights(int32_t argument, const IconLightTables& tables) {
    const uint32_t u = static_cast<uint32_t>(argument);
    const int32_t slot = u < 0x64u ? argument : 0;
    IconLights out;
    out.normal = normalLight<A>(tables.directions[1]);
    out.colour = {tables.colours[1][0], tables.colours[1][1], tables.colours[1][2],
                  Vec4{A::mul(intToFloat<A>(iconLightStep(slot + 46)), kS), A::mul(intToFloat<A>(iconLightStep(slot + 58)), kS), A::mul(intToFloat<A>(iconLightStep(slot + 70)), kS), 1.0f}};
    return out;
}

// HDD OSD 0x0023B130 with 0x0023A450: vmini and vmax of every shape's position * 2^-10 from (10, 0, 10, 1) and (-10, -20, -10, 1).
template <class A>
IconBox IconDraw<A>::box(std::span<const int16_t> positions) {
    IconBox out;
    for (size_t i = 0; i + 2 < positions.size(); i += 3) {
        const Vec4 p{A::mul(static_cast<float>(positions[i]), kPosition), A::mul(static_cast<float>(positions[i + 1]), kPosition), A::mul(static_cast<float>(positions[i + 2]), kPosition), 1.0f};
        for (int k = 0; k < 4; ++k) {
            if (p[k] < out.min[k]) out.min[k] = p[k];
            if (out.max[k] < p[k]) out.max[k] = p[k];
        }
    }
    return out;
}

// HDD OSD 0x002567D0: M = MulMatrix(VP, W); the eight corners (max x y z, then x of min, then y of min, then x of max, then the
// same with min z) through sceVu0RotTransPersN: row * (x, y, z, 1), divided by w, x y z w times 16, cvt.w.
template <class A>
std::array<std::array<int32_t, 4>, kIconBoxCorners> IconDraw<A>::corners(const IconBox& box, const Mat4& world, const Mat4& vp) {
    const Mat4 m = opening::Vu0<A>::mulMatrix(vp, world);
    const Vec4& lo = box.min;
    const Vec4& hi = box.max;
    const Vec4 points[kIconBoxCorners] = {{hi[0], hi[1], hi[2], 1}, {lo[0], hi[1], hi[2], 1}, {lo[0], lo[1], hi[2], 1}, {hi[0], lo[1], hi[2], 1},
                                          {hi[0], hi[1], lo[2], 1}, {lo[0], hi[1], lo[2], 1}, {lo[0], lo[1], lo[2], 1}, {hi[0], lo[1], lo[2], 1}};
    std::array<std::array<int32_t, 4>, kIconBoxCorners> out{};
    for (int i = 0; i < kIconBoxCorners; ++i) {
        const Vec4& c = points[i];
        Vec4 row{};
        for (int k = 0; k < 4; ++k) row[k] = A::add(A::add(A::add(A::mul(m[0][k], c[0]), A::mul(m[1][k], c[1])), A::mul(m[2][k], c[2])), A::mul(m[3][k], c[3]));
        const float q = A::div(1.0f, row[3]);
        const float v[4] = {A::mul(row[0], q), A::mul(row[1], q), A::mul(row[2], q), row[3]};
        for (int k = 0; k < 4; ++k) out[i][k] = A::toInt(A::mul(v[k], 16.0f));
    }
    return out;
}

// HDD OSD 0x002567D0: culled when any corner has x or y above 0xFFFF or z above 0xFFFFFFF, compared unsigned.
template <class A>
bool IconDraw<A>::culled(const IconBox& box, const Mat4& world, const Mat4& vp) {
    for (const auto& c : corners(box, world, vp))
        if (static_cast<uint32_t>(c[0]) > 0xffffu || static_cast<uint32_t>(c[1]) > 0xffffu || static_cast<uint32_t>(c[2]) > 0xfffffffu) return true;
    return false;
}

// HDD OSD 0x0023ACC0: the first `shapes` weight words zeroed; phase = (cvt.w(time * speed) + offset + stamp) mod divisor,
// unsigned, a negative time halved and doubled before the product; each shape's keys through 0x0023AEB8 into its index.
template <class A>
void IconDraw<A>::weights(IconSlots::Slot& slot, int32_t counter, int32_t stamp) {
    const IconSlotData& data = slot.data;
    for (uint32_t i = 0; i < data.shapes && i < kIconWeightWords; ++i) slot.weights[i] = 0.0f;
    const IconTrack& track = data.track;
    if (track.length == 0) return;
    const uint32_t u = static_cast<uint32_t>(counter);
    const float half = A::cut(static_cast<double>((u >> 1) | (u & 1)));
    const float product = A::mul(counter >= 0 ? A::cut(static_cast<double>(counter)) : A::add(half, half), asFloat(track.speedBits));
    const uint32_t sum = static_cast<uint32_t>(A::toInt(product)) + static_cast<uint32_t>(track.offset) + static_cast<uint32_t>(stamp);
    const float phase = unsignedToFloat<A>(sum % track.length);
    for (const IconKeyTrack& shape : track.shapes)
        if (shape.shape < kIconWeightWords) slot.weights[shape.shape] = keyValue<A>(shape, phase);
}

// HDD OSD 0x002567D0: nothing for a slot that is not loaded or a culled one; otherwise VU memory as the kicks leave it:
// B = VP (0..3), A = W (4..7), the stored colour matrix (8..11) and normal matrix (12..15), the weights (20..27).
template <class A>
IconKick IconDraw<A>::draw(IconSlots& slots, int32_t slot, const Mat4& world, const Mat4& vp, int32_t counter, int32_t stamp, const IconLights& lights) {
    IconKick out;
    if (!slots.loaded(slot)) return out;
    IconSlots::Slot& s = slots.slot(slot);
    if (culled(s.data.box, world, vp)) {
        out.culled = true;
        return out;
    }
    weights(s, counter, stamp);
    for (int i = 0; i < 4; ++i) {
        out.vu[kIconVuB + i] = vp[i];
        out.vu[kIconVuA + i] = world[i];
        out.vu[kIconVuColours + i] = lights.colour[i];
        out.vu[kIconVuDirections + i] = lights.normal[i];
    }
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < 4; ++k) out.vu[kIconVuWeights + i][k] = s.weights[i * 4 + k];
    out.kicked = true;
    return out;
}

#ifndef SCENE_NATIVE_ONLY
template struct IconDraw<EeArithmetic>;
#endif
template struct IconDraw<NativeArithmetic>;

}
