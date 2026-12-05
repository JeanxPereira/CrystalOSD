#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Scene/Browser/Devices.hpp"
#include "Scene/Browser/Flare.hpp"
#include "../Check.hpp"

using namespace scene;
using namespace scene::browser;
using E = Flare<EeArithmetic>;

namespace {

using Words = std::vector<uint32_t>;
int failures = 0;
int drawn = 0, tickDraws = 0, rowTicks = 0;

void expect(bool ok, const std::string& what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
        ++failures;
    }
}

float fl(uint32_t w) { return asFloat(w); }
uint32_t bits(float x) { return floatBits(x); }
Vec4 vecAt(const Words& w, size_t at) { return {fl(w[at]), fl(w[at + 1]), fl(w[at + 2]), fl(w[at + 3])}; }

Mat4 matrixAt(const Words& w, size_t at) {
    Mat4 m{};
    for (size_t r = 0; r < 4; ++r) m[r] = vecAt(w, at + r * 4);
    return m;
}

void push(Words& out, const Vec4& v) {
    for (float x : v) out.push_back(bits(x));
}

void pushColour(Words& out, const std::array<int32_t, 4>& c) {
    for (int32_t x : c) out.push_back(static_cast<uint32_t>(x));
}

void tick(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.factor = fl(in[14]);
    constants.focusStep = fl(in[15]);
    E flare(constants, in[6] != 0);
    FlareState s;
    s.mode = static_cast<int32_t>(in[0]);
    s.emptyPage = in[5] != 0;
    s.m = static_cast<int32_t>(in[3]);
    s.appear = static_cast<int32_t>(in[4]);
    s.d8 = fl(in[7]);
    s.dc = fl(in[8]);
    s.e8 = fl(in[9]);
    s.ec = fl(in[10]);
    s.f0 = fl(in[11]);
    s.f4 = fl(in[12]);
    s.angle = fl(in[13]);
    for (size_t k = 0; k < 4; ++k) {
        s.colour[k] = static_cast<int32_t>(in[16 + k]);
        s.target[k] = static_cast<int32_t>(in[20 + k]);
    }
    s.position = vecAt(in, 24);
    s.current = vecAt(in, 28);
    flare.restore(s);
    FlareGrid g;
    g.page = matrixAt(in, 32);
    g.flagged = in[48] != 0;
    g.count = static_cast<int32_t>(in[49]);
    g.cursor = static_cast<int32_t>(in[50]);
    g.first = static_cast<int32_t>(in[51]);
    g.cols = static_cast<int32_t>(in[52]);
    g.rows = static_cast<int32_t>(in[53]);
    g.f0 = fl(in[54]);
    g.f4 = fl(in[55]);
    g.item = vecAt(in, 56);
    g.slide = static_cast<int32_t>(in[60]);
    g.slideFloat = fl(in[61]);
    g.appear = static_cast<int32_t>(in[62]);
    flare.tick({static_cast<int32_t>(in[2]), in[1] != 0}, g);
    const FlareState& o = flare.state();
    Words got{static_cast<uint32_t>(o.mode), static_cast<uint32_t>(o.m), static_cast<uint32_t>(o.appear), bits(o.d8), bits(o.dc), bits(o.e8), bits(o.ec), bits(o.f0), bits(o.f4)};
    pushColour(got, o.colour);
    pushColour(got, o.target);
    push(got, o.position);
    push(got, o.current);
    push(got, o.previous);
    got.push_back(o.drawing ? 1 : 0);
    expect(got == want, "tick line " + std::to_string(line));
    if (o.drawing) ++tickDraws;
    if (s.mode == 2) ++rowTicks;
}

void slide(const Words& in, const Words& want, int line) {
    expect(bits(E::slideFloat(static_cast<int32_t>(in[0]), in[1] != 0)) == want[0], "slide line " + std::to_string(line));
}

void angle(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.angleStep = fl(in[1]);
    E flare(constants);
    FlareState s = flare.state();
    s.angle = fl(in[0]);
    flare.restore(s);
    flare.advanceAngle();
    expect(bits(flare.state().angle) == want[0], "angle line " + std::to_string(line));
}

void page(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.rootAngle = fl(in[0]);
    constants.rootY = fl(in[1]);
    Words got;
    for (const Vec4& r : E::pageMatrix(constants, fl(in[2]))) push(got, r);
    expect(got == want, "page line " + std::to_string(line));
}

void open(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.step = fl(in[0]);
    constants.size = fl(in[1]);
    const E flare(constants, in[2] != 0);
    const FlareState& s = flare.state();
    Words got{static_cast<uint32_t>(s.mode)};
    pushColour(got, s.colour);
    got.push_back(bits(s.d8));
    got.push_back(bits(s.e8));
    got.push_back(bits(s.f0));
    push(got, s.position);
    expect(got == want && s.target == s.colour && s.dc == s.d8 && s.ec == s.e8 && s.f4 == s.f0 && s.m == 0 && s.appear == 0, "open line " + std::to_string(line));
}

FlareState changing(const Words& in, size_t at) {
    FlareState s;
    s.d8 = fl(in[at]);
    s.dc = fl(in[at + 1]);
    s.ec = fl(in[at + 2]);
    s.f4 = fl(in[at + 3]);
    s.m = static_cast<int32_t>(in[at + 4]);
    return s;
}

void change(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.focusStep = fl(in[27]);
    E flare(constants);
    FlareState s = changing(in, 2);
    s.mode = static_cast<int32_t>(in[0]);
    s.position = vecAt(in, 7);
    flare.restore(s);
    flare.pageChange(static_cast<int32_t>(in[1]), matrixAt(in, 11));
    const FlareState& o = flare.state();
    Words got{static_cast<uint32_t>(o.mode), static_cast<uint32_t>(o.m), bits(o.d8), bits(o.dc), bits(o.ec), bits(o.f4)};
    pushColour(got, o.target);
    push(got, o.position);
    expect(got == want, "change line " + std::to_string(line));
}

void enter(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.focusStep = fl(in[28]);
    E flare(constants, in[2] != 0);
    FlareState s = changing(in, 3);
    s.mode = static_cast<int32_t>(in[0]);
    s.position = vecAt(in, 8);
    flare.restore(s);
    flare.enterPage(matrixAt(in, 12), in[1] != 0);
    const FlareState& o = flare.state();
    Words got{static_cast<uint32_t>(o.mode), o.emptyPage ? 1u : 0u, static_cast<uint32_t>(o.m), bits(o.d8), bits(o.dc), bits(o.ec), bits(o.f4)};
    pushColour(got, o.target);
    push(got, o.position);
    expect(got == want, "enter line " + std::to_string(line));
}

void draw(const Words& in, const Words& want, int line) {
    FlareConstants constants;
    constants.limit = fl(in[21]);
    E flare(constants);
    FlareState s;
    s.drawing = in[0] != 0;
    s.current = vecAt(in, 1);
    for (size_t k = 0; k < 4; ++k) s.colour[k] = static_cast<int32_t>(in[22 + k]);
    s.f0 = fl(in[26]);
    s.e8 = fl(in[27]);
    flare.restore(s);
    Frame frame;
    frame.width = 640;
    frame.height = 224;
    flare.draw(frame, matrixAt(in, 5));
    Words got{static_cast<uint32_t>(frame.passes.size())};
    const float offsetX = 2048.0f - 320.0f, offsetY = 2048.0f - 112.0f;
    bool state = true;
    for (const Pass& p : frame.passes) {
        const Vertex& a = p.vertices[0];
        const Vertex& b = p.vertices[1];
        got.push_back(static_cast<uint32_t>(p.material.texture));
        got.push_back(static_cast<uint32_t>(static_cast<int32_t>(std::lround((a.x + offsetX) * 16.0f))));
        got.push_back(static_cast<uint32_t>(static_cast<int32_t>(std::lround((a.y + offsetY) * 16.0f))));
        got.push_back(static_cast<uint32_t>(static_cast<int32_t>(std::lround((b.x + offsetX) * 16.0f))));
        got.push_back(static_cast<uint32_t>(static_cast<int32_t>(std::lround((b.y + offsetY) * 16.0f))));
        got.push_back(static_cast<uint32_t>(a.r) | static_cast<uint32_t>(a.g) << 8 | static_cast<uint32_t>(a.b) << 16 | static_cast<uint32_t>(a.a) << 24);
        state = state && p.vertices.size() == 2 && p.topology == PassTopology::Sprites && p.material.blend == BlendOp::Add && p.material.source == SourceKind::Texture;
        state = state && a.z == 7 && b.z == 7 && a.u == 0.0f && a.v == 0.0f && b.u == 63.0f && b.v == 63.0f && a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }
    expect(got == want && state, "draw line " + std::to_string(line));
    if (!frame.passes.empty()) ++drawn;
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
        if (kind == "tick") tick(in, out, line);
        else if (kind == "slide") slide(in, out, line);
        else if (kind == "angle") angle(in, out, line);
        else if (kind == "page") page(in, out, line);
        else if (kind == "open") open(in, out, line);
        else if (kind == "change") change(in, out, line);
        else if (kind == "enter") enter(in, out, line);
        else if (kind == "draw") draw(in, out, line);
        else expect(false, "unknown kind " + kind);
    }
    CHECK(cases == 335);
    CHECK(drawn >= 8 && tickDraws > 100 && rowTicks > 40);
    return failures;
}

using Grid = Devices<EeArithmetic>;

DeviceSlots cardOf(int32_t saves) {
    DeviceSlots slots;
    DeviceSlot& slot = slots[0];
    slot.state = CardState::Formatted;
    slot.hasSaves = saves > 0;
    slot.listCount = saves;
    for (int32_t i = 0; i < saves; ++i) {
        SaveRecord record;
        record.modelled = true;
        record.kind = 17;
        record.flags = 0x24;
        record.title = "Save " + std::to_string(i);
        record.length = static_cast<int32_t>(record.title.size());
        slot.saves.push_back(record);
    }
    return slots;
}

void step(Grid& grid, uint32_t pressed = 0, int32_t frames = 1) {
    for (int32_t i = 0; i < frames; ++i) {
        DevicesInput in;
        in.pad.pressed = i == 0 ? pressed : 0;
        in.pad.repeating = in.pad.pressed;
        grid.step(in);
    }
}

FlareConstants constants() {
    FlareConstants c;
    c.step = 0.44f;
    c.size = 41.6f;
    c.factor = 2.0f;
    c.limit = 16777215.0f;
    c.focusStep = 0.75f;
    c.angleStep = 0.025f;
    c.rootAngle = 0.5f;
    c.rootY = -8.5f;
    return c;
}

int devices() {
    Grid grid(cardOf(3), false);
    grid.setFlare(constants(), Matrix<EeArithmetic>::identity());
    CHECK(grid.flare().mode() == kFlareGrid && grid.flare().state().colour == (std::array<int32_t, 4>{0x30, 0x62, 0x80, 0x3c}));
    CHECK(grid.flare().state().target == (std::array<int32_t, 4>{118, 118, 118, 128}) && grid.flare().state().f4 == 0.0f);
    step(grid);
    CHECK(grid.flare().state().appear == 1 && grid.flare().state().drawing && grid.flare().state().e8 == 0.0f);
    step(grid, 0, 100);
    CHECK(grid.flare().state().appear == 94 && grid.flare().state().colour == grid.flare().state().target);
    CHECK(grid.flare().state().angle != 0.0f);
    CHECK(grid.flareSlot() == FlareSlot::AfterCursor && grid.flareItem() == 0);
    step(grid, browserpad::Right, 1);
    step(grid, browserpad::Cross, 1);
    CHECK(grid.onRoot());
    step(grid, 0, 60);
    CHECK(!grid.onRoot() && grid.flare().mode() == kFlareGrid);

    Grid empty(cardOf(0), false);
    empty.setFlare(constants(), Matrix<EeArithmetic>::identity());
    step(empty, 0, 40);
    step(empty, browserpad::Right, 1);
    step(empty, browserpad::Cross, 1);
    step(empty, 0, 60);
    CHECK(!empty.onRoot() && empty.flare().mode() == kFlareDeviceRow && empty.saveFocus());
    CHECK(empty.flare().state().target == (std::array<int32_t, 4>{108, 108, 108, 128}));
    CHECK(empty.flareSlot() == FlareSlot::BeforeItems);
    step(empty, 0, 40);
    CHECK(empty.flare().state().position == (Vec4{-106.0f, -58.0f, 400.0f, 1.0f}) && empty.flare().state().current == empty.flare().state().position);
    step(empty, browserpad::Circle, 1);
    step(empty, 0, 60);
    CHECK(empty.onRoot() && empty.flare().mode() == kFlareGrid && !empty.saveFocus());
    return 0;
}

}

int main(int argc, char** argv) {
    if (devices() != 0) return 1;
    if (argc > 1) {
        const int r = oracle(argv[1]);
        if (r != 0) return 1;
    }
    return failures == 0 ? 0 : 1;
}
