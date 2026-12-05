#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Scene/Browser/Devices.hpp"
#include "Scene/Browser/Transition.hpp"
#include "../Check.hpp"

using namespace scene;
using namespace scene::browser;
using T = Transition<EeArithmetic>;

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
uint32_t bits(float x) { return floatBits(x); }
Vec4 vecAt(const Words& w, size_t at) { return {fl(w[at]), fl(w[at + 1]), fl(w[at + 2]), fl(w[at + 3])}; }

void push(Words& out, const Vec4& v) {
    for (float x : v) out.push_back(bits(x));
}

void pushMatrix(Words& out, const Mat4& m) {
    for (const Vec4& r : m) push(out, r);
}

PageMotion pageOf(const Words& in) {
    PageMotion p;
    p.mode = static_cast<int32_t>(in[0]);
    p.rotationFrames = static_cast<int32_t>(in[1]);
    p.positionFrames = static_cast<int32_t>(in[2]);
    p.position = vecAt(in, 3);
    p.rotation = vecAt(in, 7);
    p.targetPosition = vecAt(in, 11);
    p.targetRotation = vecAt(in, 15);
    p.easedPosition = vecAt(in, 19);
    p.easedRotation = vecAt(in, 23);
    return p;
}

void pushEased(Words& out, const PageMotion& p) {
    push(out, p.easedPosition);
    push(out, p.easedRotation);
}

void tick(const Words& in, const Words& want, int line) {
    PageMotion p = pageOf(in);
    T::tick(p);
    Words got;
    pushEased(got, p);
    push(got, p.rotation);
    push(got, p.position);
    pushMatrix(got, p.matrix);
    expect(got == want, "tick line " + std::to_string(line));
}

void leave(const Words& in, const Words& want, int line) {
    PageMotion p;
    p.position = vecAt(in, 0);
    p.rotation = vecAt(in, 4);
    TransitionConstants k;
    k.leaveScale = fl(in[10]);
    T::leaveTarget(p, fl(in[8]), fl(in[9]), k);
    Words got;
    push(got, p.targetPosition);
    push(got, p.targetRotation);
    pushEased(got, p);
    got.push_back(static_cast<uint32_t>(p.mode));
    got.push_back(static_cast<uint32_t>(p.rotationFrames));
    got.push_back(static_cast<uint32_t>(p.positionFrames));
    expect(got == want, "leave line " + std::to_string(line));
}

void slide(const Words& in, const Words& want, int line) {
    PageMotion p;
    p.easedPosition = vecAt(in, 3);
    TransitionConstants k;
    k.slideAngle = fl(in[2]);
    T::slideStart(p, fl(in[0]), fl(in[1]), k);
    Words got;
    pushEased(got, p);
    got.push_back(static_cast<uint32_t>(p.mode));
    got.push_back(static_cast<uint32_t>(p.rotationFrames));
    got.push_back(static_cast<uint32_t>(p.positionFrames));
    expect(got == want, "slide line " + std::to_string(line));
}

void enter(const Words& in, const Words& want, int line) {
    PageMotion p;
    TransitionConstants k;
    k.entryAngle = fl(in[0]);
    k.entryY = fl(in[1]);
    T::enter(p, k, fl(in[2]));
    Words got;
    pushEased(got, p);
    push(got, p.rotation);
    push(got, p.position);
    pushMatrix(got, p.matrix);
    expect(got == want, "enter line " + std::to_string(line));
}

void set(const Words& in, const Words& want, int line) {
    ItemMotion item;
    item.angles = {fl(in[1]), fl(in[2]), fl(in[3])};
    item.counter = 7;
    TransitionConstants k;
    k.lift = fl(in[5]);
    k.leftTurn = {fl(in[6]), fl(in[7])};
    k.rightTurn = {fl(in[8]), fl(in[9])};
    k.returnRest = {fl(in[10]), fl(in[11])};
    k.returnSpin = fl(in[12]);
    k.returnLeftX = fl(in[13]);
    k.returnRight = {fl(in[14]), fl(in[15])};
    const float x = fl(in[4]);
    switch (in[0]) {
    case 0: T::setA(item, k); break;
    case 1: T::setB(item, x, k); break;
    case 2: T::setC(item, k); break;
    default: T::setD(item, x, k); break;
    }
    Words got{static_cast<uint32_t>(item.counter), item.active ? 1u : 0u};
    for (float v : item.base) got.push_back(bits(v));
    for (float v : item.delta) got.push_back(bits(v));
    expect(got == want, "set line " + std::to_string(line));
}

void pose(const Words& in, const Words& want, int line) {
    ItemMotion item;
    item.active = in[0] != 0;
    item.counter = static_cast<int32_t>(in[1]);
    item.base = {fl(in[2]), fl(in[3]), fl(in[4])};
    item.delta = {fl(in[5]), fl(in[6]), fl(in[7])};
    item.angles = {fl(in[8]), fl(in[9]), fl(in[10])};
    T::pose(item, in[11] != 0, fl(in[12]));
    Words got;
    for (float v : item.angles) got.push_back(bits(v));
    got.push_back(static_cast<uint32_t>(item.counter));
    got.push_back(item.active ? 1u : 0u);
    expect(got == want, "pose line " + std::to_string(line));
}

void scale(const Words& in, const Words& want, int line) {
    TransitionView v;
    v.pal = in[0] != 0;
    v.pageIn = static_cast<int32_t>(in[1]);
    v.step = static_cast<int32_t>(in[2]);
    v.crossed = in[3] != 0;
    v.kindNew = static_cast<int32_t>(in[4]);
    v.kindOld = static_cast<int32_t>(in[5]);
    v.control = static_cast<int32_t>(in[6]);
    expect(Words{bits(T::scale(v, in[7] != 0))} == want, "scale line " + std::to_string(line));
}

void appear(const Words& in, const Words& want, int line) {
    expect(Words{bits(T::appear(fl(in[0]), static_cast<int32_t>(in[1]), in[2] != 0))} == want, "appear line " + std::to_string(line));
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
        else if (kind == "leave") leave(in, out, line);
        else if (kind == "slide") slide(in, out, line);
        else if (kind == "enter") enter(in, out, line);
        else if (kind == "set") set(in, out, line);
        else if (kind == "pose") pose(in, out, line);
        else if (kind == "scale") scale(in, out, line);
        else if (kind == "appear") appear(in, out, line);
        else expect(false, "unknown kind " + kind);
    }
    CHECK(cases == 120 + 24 + 24 + 12 + 64 + 96 + 480 + 40);
    return failures;
}

using Grid = Devices<EeArithmetic>;

DeviceSlots cardOf() {
    DeviceSlots slots;
    DeviceSlot& slot = slots[0];
    slot.state = CardState::Formatted;
    slot.hasSaves = true;
    slot.listCount = 3;
    for (int32_t i = 0; i < 3; ++i) {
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

void step(Grid& grid, bool pal, uint32_t pressed = 0) {
    DevicesInput in;
    in.pad.pressed = pressed;
    in.pad.repeating = pressed;
    in.pal = pal;
    grid.step(in);
}

int flow(bool pal) {
    const int32_t full = pal ? 21 : 26;
    Grid grid(cardOf(), pal);
    step(grid, pal);
    step(grid, pal, browserpad::Right);
    CHECK(grid.pageIn() == full && grid.pageStep() == 1);
    step(grid, pal, browserpad::Cross);
    CHECK(grid.onRoot() && grid.pageIn() == full - 1 && grid.pageStep() == -1);
    for (int32_t c = full - 2; c >= 1; --c) {
        step(grid, pal);
        CHECK(grid.onRoot() && grid.pageIn() == c);
    }
    step(grid, pal);
    CHECK(!grid.onRoot() && grid.pageIn() == 0 && grid.pageStep() == 1);
    for (int32_t c = 1; c <= full; ++c) {
        step(grid, pal);
        CHECK(!grid.onRoot() && grid.pageIn() == c);
    }
    step(grid, pal, browserpad::Circle);
    CHECK(!grid.onRoot() && grid.pageIn() == full - 1 && grid.pageStep() == -1);
    for (int32_t c = full - 2; c >= 1; --c) step(grid, pal);
    CHECK(!grid.onRoot() && grid.pageIn() == 1);
    step(grid, pal);
    CHECK(grid.onRoot() && grid.pageIn() == 0 && grid.pageStep() == 1);
    for (int32_t c = 1; c <= full; ++c) step(grid, pal);
    CHECK(grid.onRoot() && grid.pageIn() == full);
    return 0;
}

}

int main(int argc, char** argv) {
    if (flow(false) != 0 || flow(true) != 0) return 1;
    if (argc > 1 && oracle(argv[1]) != 0) return 1;
    return failures == 0 ? 0 : 1;
}
