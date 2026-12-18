#include "../Check.hpp"
#include "Scene/Interpolate.hpp"

namespace {

using namespace scene;

Frame oneSprite(float x, uint8_t red, float u) {
    Frame frame;
    Pass pass;
    pass.topology = PassTopology::Sprites;
    pass.material.source = SourceKind::Texture;
    pass.vertices = {Vertex{x, 10, 100, u, 0, 1, red, 0, 0, 0x80}, Vertex{x + 8, 18, 100, u + 8, 8, 1, red, 0, 0, 0x80}};
    frame.passes.push_back(pass);
    return frame;
}

}

int main() {
    const Frame a = oneSprite(100, 0, 0), b = oneSprite(110, 200, 4);
    const Frame half = interpolate(a, b, 0.5f);
    CHECK(half.passes.at(0).vertices.at(0).x == 105);
    CHECK(half.passes.at(0).vertices.at(1).x == 113);
    CHECK(half.passes.at(0).vertices.at(0).r == 100);
    CHECK(half.passes.at(0).vertices.at(0).u == 2);
    CHECK(interpolate(a, b, 0.0f).passes.at(0).vertices.at(0).x == 100);
    CHECK(interpolate(a, b, 1.0f).passes.at(0).vertices == b.passes.at(0).vertices);

    const Frame far = oneSprite(400, 0, 0);
    CHECK(interpolate(far, b, 0.5f).passes.at(0).vertices == b.passes.at(0).vertices);

    Frame other = a;
    other.passes.at(0).material.blend = BlendOp::Add;
    CHECK(interpolate(other, b, 0.5f).passes.at(0).vertices == b.passes.at(0).vertices);

    Frame more = a;
    more.passes.push_back(a.passes.at(0));
    CHECK(interpolate(more, b, 0.5f).passes.size() == 1);
    CHECK(interpolate(more, b, 0.5f).passes.at(0).vertices == b.passes.at(0).vertices);

    Frame meshA, meshB;
    Pass rod;
    rod.mesh = MeshDraw{};
    rod.mesh->modelView[12] = 10;
    rod.mesh->a = 0;
    meshA.passes.push_back(rod);
    rod.mesh->modelView[12] = 20;
    rod.mesh->a = 0x80;
    meshB.passes.push_back(rod);
    const Frame meshHalf = interpolate(meshA, meshB, 0.25f);
    CHECK(meshHalf.passes.at(0).mesh->modelView[12] == 12.5f);
    CHECK(meshHalf.passes.at(0).mesh->a == 32);
    return 0;
}
