#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Scene/Browser/IconSlots.hpp"
#include "Scene/Browser/IconVu.hpp"
#include "../Check.hpp"

using namespace scene;
using namespace scene::browser;

namespace {

std::vector<uint32_t> words(std::istringstream& in, const std::string& stop) {
    std::vector<uint32_t> out;
    std::string token;
    while (in >> token) {
        if (token == stop) break;
        out.push_back(static_cast<uint32_t>(std::stoul(token, nullptr, 16)));
    }
    return out;
}

template <class A>
int run(const char* path, const char* name) {
    std::ifstream file(path);
    CHECK(file.good());
    IconVu<A> vu;
    std::string line;
    int draws = 0, chunks = 0, bad = 0, meshes = 0;
    long vertices = 0, culled = 0;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string kind;
        in >> kind;
        if (kind == "draw") {
            int32_t shapes = 0;
            in >> shapes;
            const std::vector<uint32_t> w = words(in, "");
            CHECK(w.size() == kIconVuQuads * 4);
            std::array<Vec4, kIconVuQuads> memory{};
            for (size_t i = 0; i < w.size(); ++i) memory[i / 4][i % 4] = asFloat(w[i]);
            vu.beginDraw(shapes, memory);
            ++draws;
        } else if (kind == "mesh") {
            const std::vector<uint32_t> head = words(in, "|");
            const std::vector<uint32_t> want = words(in, "");
            CHECK(head.size() >= 7);
            IconMesh mesh;
            mesh.shapes = head[0];
            mesh.flags = head[1];
            mesh.vertexCount = head[2];
            size_t at = 7;
            for (size_t k = 0; k < head[3]; ++k) mesh.positions.push_back(static_cast<int16_t>(head[at++]));
            for (size_t k = 0; k < head[4]; ++k) mesh.normals.push_back(static_cast<int16_t>(head[at++]));
            for (size_t k = 0; k < head[5]; ++k) mesh.uvs.push_back(static_cast<int16_t>(head[at++]));
            for (size_t k = 0; k < head[6]; ++k) mesh.colours.push_back(static_cast<uint8_t>(head[at++]));
            const std::vector<std::vector<IconQuad>> built = iconChunks(mesh);
            size_t w = 1;
            bool same = !want.empty() && built.size() == want[0];
            for (size_t c = 0; same && c < built.size(); ++c) {
                const size_t length = want[w++];
                same = length == built[c].size() * 4;
                for (size_t i = 0; same && i < length; ++i) {
                    same = built[c][i / 4][i % 4] == want[w + i];
                }
                w += length;
            }
            if (!same) {
                ++bad;
                std::fprintf(stderr, "FAIL %s mesh with %u shapes, %u vertices\n", name, mesh.shapes, mesh.vertexCount);
            }
            ++meshes;
        } else if (kind == "chunk") {
            const std::vector<uint32_t> input = words(in, "|");
            const std::vector<uint32_t> want = words(in, "");
            CHECK(input.size() % 4 == 0);
            std::vector<IconQuad> quads(input.size() / 4);
            for (size_t i = 0; i < input.size(); ++i) quads[i / 4][i % 4] = input[i];
            const std::vector<IconQuad>& got = vu.runChunk(quads);
            const size_t n = (want.size() / 4 - 1) / 3;
            bool same = got.size() * 4 == want.size();
            for (size_t i = 0; same && i < want.size(); ++i) same = got[i / 4][i % 4] == want[i];
            if (!same) {
                ++bad;
                std::fprintf(stderr, "FAIL %s chunk %d (%zu vertices)\n", name, chunks, n);
                for (size_t i = 0; i < want.size() && i / 4 < got.size(); ++i)
                    if (got[i / 4][i % 4] != want[i]) {
                        std::fprintf(stderr, "  word %zu (quad %zu lane %zu): got %08x want %08x\n", i, i / 4, i % 4, got[i / 4][i % 4], want[i]);
                        break;
                    }
            }
            for (size_t v = 0; v < n; ++v) culled += want[4 * (3 + 3 * v) + 3] == 0x8000u;
            vertices += static_cast<long>(n);
            ++chunks;
        }
    }
    std::printf("%s: %d draws, %d chunks, %ld vertices (%ld with ADC), %d differ\n", name, draws, chunks, vertices, culled, bad);
    CHECK(chunks > 0 && culled > 0 && culled < vertices);
    return bad == 0 ? 0 : 1;
}

int triangles() {
    IconGsState state;
    std::vector<IconQuad> packet;
    packet.push_back({0x8000u | 6u, 0x30418000u | (1u << 18) | (1u << 19) | 0x4000u, 0x412u, 0u});
    const auto vertex = [&](float s, float t, float q, uint32_t colour, uint32_t x, uint32_t y, uint32_t z, uint32_t w) {
        packet.push_back({floatBits(s), floatBits(t), floatBits(q), 0u});
        packet.push_back({colour, colour + 1, colour + 2, colour + 3});
        packet.push_back({x, y, z, w});
    };
    for (uint32_t v = 0; v < 3; ++v) vertex(0.5f * float(v), 0.25f, 0.5f, 10u * (v + 1), (1728u + 10u * v) * 16u, 1936u * 16u + 8u, 0x123450u, 15u);
    for (uint32_t v = 0; v < 3; ++v) vertex(0.0f, 0.0f, 1.0f, 100u, 1728u * 16u, 1936u * 16u, 0x10u, v == 2 ? 0x8000u : 15u);
    const IconTriangles out = iconTriangles(packet, state, 1728.0f, 1936.0f);
    CHECK(out.vertices.size() == 3);
    CHECK(out.gouraud && out.textured && out.antialias && !out.blend);
    CHECK(out.vertices[1].x == 10.0f && out.vertices[1].y == 0.5f);
    CHECK(out.vertices[2].z == 0x12345u);
    CHECK(out.vertices[2].u == 1.0f && out.vertices[2].q == 0.5f);
    CHECK(out.vertices[2].r == 30 && out.vertices[2].a == 33);
    IconSlots slots;
    const int32_t first = slots.loadPicture(11, 5);
    CHECK(slots.entry(first).path == "OSDPIC11" && slots.entry(first).inUse);
    slots.install(first, slots.entry(first).path, IconSlotData{}, 5);
    slots.clear();
    CHECK(slots.loadPicture(11, 6) == first && slots.loaded(first));
    return 0;
}

}

int main(int argc, char** argv) {
    CHECK(argc >= 2);
    if (triangles() != 0) return 1;
    return run<EeArithmetic>(argv[1], "EeArithmetic");
}
