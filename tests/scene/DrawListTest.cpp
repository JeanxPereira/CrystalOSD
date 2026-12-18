#include <stdexcept>

#include "../Check.hpp"
#include "Scene/DrawList.hpp"

namespace {

using namespace scene;

float firstX(Frame& frame, Anchor anchor, Material material = Material{}) {
    frame.passes.clear();
    DrawList out(frame, false);
    out.state({"test", TargetName::Display, PassTopology::Sprites, material, false, std::nullopt, anchor});
    out.sprite(Vertex{10, 0, 0, 0, 0, 1, 1, 1, 1, 1}, Vertex{20, 5, 0, 0, 0, 1, 1, 1, 1, 1});
    return frame.passes.at(0).vertices.at(0).x;
}

}

int main() {
    Frame frame;
    CHECK(layoutLeft(640) == 0);
    CHECK(layoutLeft(854) == 107);
    CHECK(edgeAnchor(0x16) == Anchor::Left);
    CHECK(edgeAnchor(319) == Anchor::Left);
    CHECK(edgeAnchor(320) == Anchor::Right);
    CHECK(edgeAnchor(0x1d0) == Anchor::Right);
    CHECK(firstX(frame, Anchor::Centre) == 10);
    CHECK(firstX(frame, Anchor::Right) == 10);

    frame.width = 854;
    frame.left = layoutLeft(frame.width);
    CHECK(firstX(frame, Anchor::Frame) == 10);
    CHECK(firstX(frame, Anchor::Centre) == 117);
    CHECK(firstX(frame, Anchor::Right) == 224);
    CHECK(firstX(frame, Anchor::Left) == 10);

    Material target = fromTarget(TargetName::Display, true, 640, 224);
    CHECK(firstX(frame, Anchor::Frame, target) == 10);
    bool thrown = false;
    try {
        firstX(frame, Anchor::Centre, target);
    } catch (const std::logic_error&) {
        thrown = true;
    }
    CHECK(thrown);
    return 0;
}
