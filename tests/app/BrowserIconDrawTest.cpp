#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Scene/Browser/IconDraw.hpp"
#include "../Check.hpp"

using namespace scene;
using namespace scene::browser;
using E = IconDraw<EeArithmetic>;

namespace {

using Words = std::vector<uint32_t>;
int failures = 0;

void expect(bool ok, const std::string& what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
        ++failures;
    }
}

float fl(uint32_t w) { return asFloat(w); }

Mat4 matrixAt(const Words& w, size_t at) {
    Mat4 m{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) m[r][c] = fl(w[at + r * 4 + c]);
    return m;
}

Words bitsOf(const Mat4& m) {
    Words out;
    for (const Vec4& row : m)
        for (float x : row) out.push_back(floatBits(x));
    return out;
}

bool same(const Words& got, const Words& want, size_t at = 0) {
    if (got.size() + at > want.size()) return false;
    for (size_t i = 0; i < got.size(); ++i)
        if (got[i] != want[at + i]) return false;
    return true;
}

Vec4 vecAt(const Words& w, size_t at) { return {fl(w[at]), fl(w[at + 1]), fl(w[at + 2]), fl(w[at + 3])}; }

void vp(const Words& in, const Words& out, int line) {
    IconCamera camera;
    camera.position = {fl(in[0]), fl(in[1]), fl(in[2]), 1.0f};
    camera.angles = {fl(in[3]), fl(in[4]), fl(in[5])};
    camera.distance = fl(in[6]);
    camera.pal = in[7] != 0;
    expect(same(bitsOf(E::viewProjection(camera)), out), "vp line " + std::to_string(line));
}

void item(const Words& in, const Words& out, int line, bool header = false) {
    IconItem it;
    it.angles = {fl(in[0]), fl(in[1]), fl(in[2])};
    it.position = {fl(in[3]), fl(in[4]), fl(in[5])};
    it.scale = fl(in[6]);
    it.flags = static_cast<int32_t>(in[7]);
    it.stamp = static_cast<int32_t>(in[8]);
    it.mode = static_cast<int32_t>(in[9]);
    it.index = static_cast<int32_t>(in[10]);
    IconRoot root;
    root.page = matrixAt(in, 11);
    root.z = fl(in[27]);
    IconGlobals g;
    g.scaleOffset = static_cast<int32_t>(in[28]);
    g.scaleState = static_cast<int32_t>(in[29]);
    g.stampBase = static_cast<int32_t>(in[30]);
    g.stampSpan = static_cast<int32_t>(in[31]);
    g.pageState = static_cast<int32_t>(in[32]);
    const IconWorld w = header ? E::headerWorld(it, root.z, g) : E::itemWorld(it, root, g);
    const std::string where = (header ? " header world line " : " item line ") + std::to_string(line);
    Words head;
    for (float x : w.angles) head.push_back(floatBits(x));
    for (float x : w.position) head.push_back(floatBits(x));
    head.push_back(floatBits(w.scale));
    head.push_back(floatBits(it.scale));
    head.push_back(w.lightArgument ? 1 : 0);
    head.push_back(w.lightArgument ? static_cast<uint32_t>(*w.lightArgument) : 0);
    head.push_back(w.near ? 1 : 0);
    expect(same(head, out), "head" + where);
    expect(same(bitsOf(w.world), out, 13), "W" + where);
}

IconLightTables tablesAt(const Words& in, size_t at) {
    IconLightTables t;
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < 3; ++i) t.directions[k][i] = vecAt(in, at + (k * 3 + i) * 4);
    at += 24;
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < 3; ++i) t.colours[k][i] = vecAt(in, at + (k * 3 + i) * 4);
    at += 24;
    for (int k = 0; k < 2; ++k) t.ambient[k] = vecAt(in, at + k * 4);
    return t;
}

void headerUpdate(const Words& in, const Words& out, int line) {
    IconItem it;
    it.flags = static_cast<int32_t>(in[0]);
    it.counter = static_cast<int32_t>(in[1]);
    it.angles = {fl(in[5]), 0.0f, 0.0f};
    it.scale = fl(in[6]);
    it.position = {0.0f, 0.0f, fl(in[7])};
    E::headerUpdate(it, {static_cast<int32_t>(in[2]), static_cast<int32_t>(in[3]), in[4] != 0});
    const Words got = {static_cast<uint32_t>(it.counter), floatBits(it.scale), floatBits(it.angles[0]), floatBits(it.position[2])};
    expect(same(got, out), "header update line " + std::to_string(line));
}

void headerView(const Words& in, const Words& out, int line) {
    const int32_t mode = static_cast<int32_t>(in[0]);
    const Mat4 vp = matrixAt(in, 3);
    const Mat4 got = E::headerView(mode, in[1] != 0, in[2] != 0, vp);
    expect(floatBits(iconHeaderY(mode)) == out[0] && same(bitsOf(got), out, 1), "header view line " + std::to_string(line));
}

void headerGate(const Words& in, const Words& out, int line) {
    const IconHeaderGate gate{static_cast<int32_t>(in[0]), static_cast<int32_t>(in[1]), static_cast<int32_t>(in[2]), static_cast<int32_t>(in[3]), in[4] != 0};
    expect(iconHeaderSkipped(gate) == (out[0] != 0), "header gate line " + std::to_string(line));
}

void lights(const Words& in, const Words& out, bool row, int line) {
    const IconLightTables t = tablesAt(in, 1);
    const IconLights l = row ? E::rowLights(static_cast<int32_t>(in[0]), t) : E::itemLights(static_cast<int32_t>(in[0]), t);
    Words got = bitsOf(l.colour);
    const Words normal = bitsOf(l.normal);
    got.insert(got.end(), normal.begin(), normal.end());
    expect(same(got, out), std::string(row ? "row" : "lights") + " line " + std::to_string(line));
}

void box(const Words& in, const Words& out, int line) {
    std::vector<int16_t> p;
    for (size_t i = 1; i < in.size(); ++i) p.push_back(static_cast<int16_t>(static_cast<int32_t>(in[i])));
    const IconBox b = E::box(p);
    Words got;
    for (float x : b.min) got.push_back(floatBits(x));
    for (float x : b.max) got.push_back(floatBits(x));
    expect(same(got, out), "box line " + std::to_string(line));
}

void cull(const Words& in, const Words& out, int line) {
    IconBox b;
    b.min = vecAt(in, 0);
    b.max = vecAt(in, 4);
    const Mat4 world = matrixAt(in, 8), view = matrixAt(in, 24);
    const bool culled = E::culled(b, world, view);
    expect(culled == (out[0] != 0), "cull outcome line " + std::to_string(line));
    Words got;
    for (const auto& c : E::corners(b, world, view))
        for (int32_t v : c) got.push_back(static_cast<uint32_t>(v));
    expect(same(got, out, 1), "corners line " + std::to_string(line));
}

void weights(const Words& in, const Words& out, int line) {
    IconSlotData data;
    data.shapes = in[0];
    data.headerFloat = fl(in[1]);
    data.track.length = in[2];
    data.track.speedBits = in[3];
    data.track.offset = static_cast<int32_t>(in[4]);
    size_t at = 6;
    for (uint32_t s = 0; s < in[5]; ++s) {
        IconKeyTrack shape;
        shape.shape = in[at++];
        const uint32_t n = in[at++];
        for (uint32_t k = 0; k < n; ++k) {
            shape.keys.push_back({in[at], in[at + 1]});
            at += 2;
        }
        data.track.shapes.push_back(shape);
    }
    const int32_t counter = static_cast<int32_t>(in[at]), stamp = static_cast<int32_t>(in[at + 1]);
    IconSlots slots;
    slots.load(0, "BIDATA-SYSTEM", 100, 0, [&] { return std::optional<IconSlotData>(data); });
    IconSlots::Slot& slot = slots.slot(0);
    E::weights(slot, counter, stamp);
    Words got;
    for (float x : slot.weights) got.push_back(floatBits(x));
    expect(same(got, out), "weights line " + std::to_string(line));
}

int oracle(const char* path) {
    std::ifstream file(path);
    CHECK(file.good());
    std::string text;
    int line = 0, cases = 0;
    while (std::getline(file, text)) {
        ++line;
        std::istringstream words(text);
        std::string kind, token;
        words >> kind;
        Words in, out;
        bool right = false;
        while (words >> token) {
            if (token == "|") {
                right = true;
                continue;
            }
            (right ? out : in).push_back(static_cast<uint32_t>(std::stoull(token, nullptr, 16)));
        }
        ++cases;
        if (kind == "vp") vp(in, out, line);
        else if (kind == "item") item(in, out, line);
        else if (kind == "hworld") item(in, out, line, true);
        else if (kind == "hupdate") headerUpdate(in, out, line);
        else if (kind == "hview") headerView(in, out, line);
        else if (kind == "hgate") headerGate(in, out, line);
        else if (kind == "row") lights(in, out, true, line);
        else if (kind == "lights") lights(in, out, false, line);
        else if (kind == "box") box(in, out, line);
        else if (kind == "cull") cull(in, out, line);
        else if (kind == "weights") weights(in, out, line);
        else expect(false, "unknown kind " + kind);
    }
    CHECK(cases == 171);
    return failures;
}

IconSlotData dataOf(float header) {
    IconSlotData d;
    d.shapes = 2;
    d.headerFloat = header;
    return d;
}

int cacheRules() {
    IconSlots cache;
    int reads = 0;
    const auto parser = [&](float h) { return [&reads, h] { ++reads; return std::optional<IconSlotData>(dataOf(h)); }; };

    // HDD OSD 0x0025A810: the first free entry with the smallest stamp; the first wins a tie.
    IconLoadResult a = cache.load(0, "A", 1000, 10, parser(1));
    CHECK(a.result == IconLoad::Loaded && a.slot == 0 && cache.entry(0).path == "mc0:A" && cache.entry(0).inUse && cache.entry(0).stamp == 11);
    CHECK(cache.slot(0).weights[kIconHeaderWeight] == 1.0f && cache.loaded(0));
    IconLoadResult b = cache.load(0, "B", 1000, 20, parser(2));
    CHECK(b.result == IconLoad::Loaded && b.slot == 1);
    CHECK(reads == 2);
    IconLoadResult hit = cache.load(0, "A", 1000, 30, parser(9));
    CHECK(hit.result == IconLoad::Hit && hit.slot == 0 && reads == 2 && cache.entry(0).stamp == 31);
    CHECK(cache.slot(0).weights[kIconHeaderWeight] == 1.0f);

    // HDD OSD 0x0025AFE8: the page setup clears the in-use words, the paths stay and still hit.
    cache.clear();
    CHECK(!cache.entry(0).inUse && !cache.entry(1).inUse && cache.entry(0).path == "mc0:A");
    IconSlots::Allocation again = cache.allocate("mc0:B");
    CHECK(again.hit && again.slot == 1);
    CHECK(cache.load(0, "B", 1000, 40, parser(9)).result == IconLoad::Hit && cache.entry(1).inUse && cache.entry(1).stamp == 41);

    // Smallest stamp among the free entries: slot 0 has 31, entry 1 is in use now, so a miss takes entry 2 (stamp 0).
    CHECK(cache.load(0, "C", 1000, 50, parser(3)).slot == 2);

    // A tie goes to the first entry.
    IconSlots tie;
    for (int i = 0; i < kIconSlots; ++i) {
        tie.load(0, "N" + std::to_string(i), 100, 100, parser(1));
    }
    tie.clear();
    CHECK(tie.load(0, "X", 100, 200, parser(1)).slot == 0);
    tie.clear();
    tie.touch(0, true, 500);
    CHECK(tie.allocate("zzz").slot == 1);

    // The smallest stamp wins over position.
    IconSlots order;
    for (int i = 0; i < kIconSlots; ++i) order.load(0, "N" + std::to_string(i), 100, 1000 - i, parser(1));
    order.clear();
    CHECK(order.allocate("new").slot == kIconSlots - 1);

    // None free: slot 0, whatever it held; its data is freed and replaced.
    IconSlots full;
    for (int i = 0; i < kIconSlots; ++i) full.load(0, "N" + std::to_string(i), 100, i, parser(1));
    CHECK(full.allocate("late").slot == 0 && !full.allocate("late").hit);
    CHECK(full.load(0, "late", 100, 99, parser(5)).slot == 0 && full.entry(0).path == "mc0:late" && full.slot(0).weights[kIconHeaderWeight] == 5.0f);

    // HDD OSD 0x0023C960: a file of 0x130000 bytes or more gives -4 with no parse, the entry cleared, then OSDPIC11.
    IconSlots limit;
    reads = 0;
    IconLoadResult big = limit.load(0, "BIG", kIconReadLimit, 5, parser(1));
    CHECK(big.result == IconLoad::Failed && reads == 0);
    CHECK(big.pictureSlot == 0 && limit.entry(0).path == "OSDPIC11" && limit.entry(0).inUse && limit.entry(0).stamp == 6 && !limit.loaded(0));
    IconLoadResult edge = limit.load(0, "EDGE", kIconReadLimit - 1, 7, parser(2));
    CHECK(edge.result == IconLoad::Loaded && reads == 1 && edge.slot == 1);

    // A rejected file: the entry cleared, the picture loaded, and the picture hits afterwards.
    IconSlots bad;
    IconLoadResult rejected = bad.load(0, "BAD", 10, 1, [] { return std::optional<IconSlotData>(); });
    CHECK(rejected.result == IconLoad::Failed && rejected.slot == 0 && rejected.pictureSlot == 0 && bad.entry(0).path == "OSDPIC11");
    IconLoadResult second = bad.load(0, "BAD2", 10, 2, [] { return std::optional<IconSlotData>(); });
    CHECK(second.result == IconLoad::Failed && second.pictureSlot == 0 && bad.entry(0).stamp == 3);
    CHECK(bad.entry(1).path.empty() && !bad.entry(1).inUse && bad.entry(1).stamp == 0);

    // HDD OSD 0x00256788: a miss frees the slot it reuses.
    IconSlots reuse;
    reuse.load(0, "OLD", 10, 1, parser(1));
    reuse.clear();
    for (int i = 1; i < kIconSlots; ++i) reuse.touch(i, true, 5);
    reuse.load(0, "NEW", 10, 9, [] { return std::optional<IconSlotData>(); });
    CHECK(!reuse.loaded(0));
    return 0;
}

int drawRules() {
    IconSlots slots;
    IconSlotData d = dataOf(0.5f);
    d.box.min = {-0.5f, -1.0f, -0.5f, 1.0f};
    d.box.max = {1.0f, 0.5f, 0.5f, 1.0f};
    d.track.length = 100;
    d.track.speedBits = floatBits(1.0f);
    d.track.shapes.push_back({1, {{floatBits(0.0f), floatBits(0.0f)}, {floatBits(100.0f), floatBits(10.0f)}}});
    slots.load(0, "ICON", 10, 0, [&] { return std::optional<IconSlotData>(d); });
    const Mat4 vp = E::viewProjection(IconCamera{});
    const IconLights lights;
    Mat4 world = Matrix<EeArithmetic>::identity();
    world[3] = {0, 0, 100, 1};

    IconKick k = E::draw(slots, 0, world, vp, 25, 0, lights);
    CHECK(k.kicked && !k.culled);
    CHECK(k.vu[kIconVuB + 1][1] == vp[1][1] && k.vu[kIconVuA + 3][2] == 100.0f);
    CHECK(k.vu[kIconVuWeights + 0][1] == 2.5f && k.vu[kIconVuWeights + 4][0] == 0.5f && k.vu[kIconVuWeights + 0][0] == 0.0f);
    CHECK(k.vu[kIconVuP][0] == 0.0f);

    world[3] = {-4000, 0, 50, 1};
    k = E::draw(slots, 0, world, vp, 25, 0, lights);
    CHECK(!k.kicked && k.culled);
    CHECK(!E::draw(slots, 1, world, vp, 25, 0, lights).kicked && !E::draw(slots, 44, world, vp, 25, 0, lights).kicked);

    CHECK(iconNextFrameCounter(5) == 6 && iconNextFrameCounter(INT64_MAX) == 0 && iconNextFrameCounter(-1) == 0);
    CHECK(iconLightStep(0) == 128 && iconLightStep(14) == 128 - (14 * 128) / 15 && iconLightStep(15) == 0 && iconLightStep(20) == 0 && iconLightStep(21) == 0 && iconLightStep(35) == (14 * 128) / 15 && iconLightStep(36) == 128);
    return 0;
}

}

int main(int argc, char** argv) {
    if (cacheRules() != 0 || drawRules() != 0) return 1;
    if (argc > 1) {
        const int r = oracle(argv[1]);
        if (r != 0) return 1;
    }
    return failures == 0 ? 0 : 1;
}
