#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "Assets/IconImage.hpp"
#include "Assets/MemoryCard.hpp"
#include "Assets/Resources.hpp"
#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Browser/IconSlots.hpp"
#include "Scene/Browser/IconVertices.hpp"
#include "Scene/Browser/IconVu.hpp"
#include "Scene/Math/Numeric.hpp"
#include "../Check.hpp"

namespace {

using namespace scene;
using namespace scene::browser;

constexpr const char* kCard = "D:/CodingProjects/Watson/Runtime/captures/hddosd-110U-browser-detail-3.ps2";
constexpr int kRandomCasesPerShape = 3000;
constexpr float kOffsetX = 1728.0f, kOffsetY = 1824.0f;

struct Random {
    uint64_t state;
    uint64_t next() {
        uint64_t z = (state += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    uint32_t below(uint32_t n) { return uint32_t(next() % n); }
    bool chance(uint32_t n) { return below(n) == 0; }
    float unit() { return float(next() >> 40) / 16777216.0f; }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
};

float wild(Random& r) {
    switch (r.below(14)) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return asFloat(r.below(0x00800000u) | (r.chance(2) ? 0x80000000u : 0u));
    case 3: return asFloat(0x7f800000u | (r.chance(2) ? 0x80000000u : 0u));
    case 4: return asFloat(0x7f800001u + r.below(0x007ffffeu) + (r.chance(2) ? 0x80000000u : 0u));
    case 5: return r.chance(2) ? kMaxFloat : -kMaxFloat;
    case 6: return asFloat(r.below(0xffffffffu));
    case 7: return r.range(-1e30f, 1e30f);
    case 8: return r.range(-1e-30f, 1e-30f);
    case 9: return r.chance(2) ? 1.0f : -1.0f;
    case 10: return r.range(-1e6f, 1e6f);
    default: return r.range(-4.0f, 4.0f);
    }
}

constexpr uint32_t kWildOdds[] = {0, 40, 8, 3};

float entry(Random& r, float scale, uint32_t wildOdds) {
    if (wildOdds != 0 && r.chance(wildOdds)) return wild(r);
    return r.range(-1.0f, 1.0f) * scale;
}

Mat4 randomMatrix(Random& r, float scale, uint32_t wildOdds) {
    Mat4 m;
    for (Vec4& row : m)
        for (float& v : row) v = entry(r, scale, wildOdds);
    return m;
}

Mat4 rotation(Random& r, float scale, const Vec4& translation) {
    const float a = r.range(-3.2f, 3.2f), b = r.range(-3.2f, 3.2f), c = r.range(-3.2f, 3.2f);
    const float sa = std::sin(a), ca = std::cos(a), sb = std::sin(b), cb = std::cos(b), sc = std::sin(c), cc = std::cos(c);
    Mat4 m{{{cb * cc, cb * sc, -sb, 0}, {sa * sb * cc - ca * sc, sa * sb * sc + ca * cc, sa * cb, 0}, {ca * sb * cc + sa * sc, ca * sb * sc - sa * cc, ca * cb, 0}, translation}};
    for (int i = 0; i < 3; ++i)
        for (float& v : m[static_cast<size_t>(i)]) v *= scale;
    return m;
}

struct Pose {
    Mat4 vp{}, world{}, colour{}, normal{};
    std::array<float, 32> weights{};
};

Mat4 camera(Random& r) {
    IconCamera cam;
    cam.pal = r.chance(2);
    cam.position = {r.range(-50.0f, 50.0f), r.range(-50.0f, 50.0f), r.range(-300.0f, 0.0f), 1.0f};
    cam.angles = {r.range(-0.4f, 0.4f), r.range(-0.8f, 0.8f), r.range(-0.4f, 0.4f)};
    cam.distance = r.range(400.0f, 2000.0f);
    return IconDraw::viewProjection(cam);
}

Pose sanePose(Random& r) {
    Pose p;
    p.vp = camera(r);
    p.world = rotation(r, r.range(1.0f, 40.0f), {r.range(-300.0f, 300.0f), r.range(-300.0f, 300.0f), r.range(50.0f, 900.0f), 1.0f});
    const float lightScale = r.range(0.2f, 6.0f);
    p.colour = randomMatrix(r, lightScale, 0);
    p.normal = randomMatrix(r, r.range(0.5f, 2.0f), 0);
    for (size_t i = 0; i < 8; ++i) p.weights[i] = r.range(-0.5f, 1.5f);
    p.weights[16] = r.chance(3) ? r.range(-1e5f, 1e5f) : 0.0f;
    return p;
}

Pose wildPose(Random& r) {
    static constexpr float kScales[] = {1e-30f, 1e-10f, 1e-3f, 1.0f, 1e3f, 1e10f, 1e30f};
    const auto scale = [&] { return kScales[r.below(7)]; };
    const uint32_t odds = kWildOdds[1 + r.below(3)];
    Pose p;
    p.vp = r.chance(2) ? camera(r) : randomMatrix(r, scale(), odds);
    p.world = r.chance(2) ? rotation(r, scale(), {entry(r, scale(), odds), entry(r, scale(), odds), entry(r, scale(), odds), 1.0f}) : randomMatrix(r, scale(), odds);
    p.colour = randomMatrix(r, scale(), odds);
    p.normal = randomMatrix(r, scale(), odds);
    for (size_t i = 0; i < 8; ++i) p.weights[i] = entry(r, r.chance(2) ? 1.0f : scale(), odds);
    p.weights[16] = entry(r, scale(), odds);
    return p;
}

std::array<Vec4, kIconVuQuads> memoryOf(const Pose& p) {
    std::array<Vec4, kIconVuQuads> mem{};
    for (size_t i = 0; i < 4; ++i) {
        mem[kIconVuB + i] = p.vp[i];
        mem[kIconVuA + i] = p.world[i];
        mem[kIconVuColours + i] = p.colour[i];
        mem[kIconVuDirections + i] = p.normal[i];
    }
    for (size_t i = 0; i < 8; ++i)
        for (size_t k = 0; k < 4; ++k) mem[kIconVuWeights + i][k] = p.weights[i * 4 + k];
    return mem;
}

std::string hex(const Vertex& v) {
    char text[200];
    std::snprintf(text, sizeof text, "x %08x y %08x z %08x u %08x v %08x q %08x rgba %02x%02x%02x%02x", floatBits(v.x), floatBits(v.y), v.z, floatBits(v.u), floatBits(v.v), floatBits(v.q),
                  v.r, v.g, v.b, v.a);
    return text;
}

bool same(const Vertex& a, const Vertex& b) {
    return floatBits(a.x) == floatBits(b.x) && floatBits(a.y) == floatBits(b.y) && a.z == b.z && floatBits(a.u) == floatBits(b.u) && floatBits(a.v) == floatBits(b.v) &&
           floatBits(a.q) == floatBits(b.q) && a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

struct Totals {
    uint64_t cases = 0, vertices = 0, dropped = 0, empty = 0;
};

IconVu g_vu;
IconGsState g_gs;
std::map<uint32_t, Totals> g_totals;

bool compare(const std::string& label, uint64_t seed, const IconMesh& mesh, const Pose& pose) {
    const std::vector<std::vector<IconQuad>> chunks = iconChunks(mesh);
    g_vu.beginDraw(static_cast<int32_t>(mesh.shapes), memoryOf(pose));
    std::vector<Vertex> expected;
    for (const std::vector<IconQuad>& chunk : chunks) {
        const IconTriangles triangles = iconTriangles(g_vu.runChunk(chunk), g_gs, kOffsetX, kOffsetY);
        expected.insert(expected.end(), triangles.vertices.begin(), triangles.vertices.end());
    }
    IconShade shade;
    shade.clip = iconClip(pose.vp, pose.world);
    shade.normal = pose.normal;
    shade.colour = pose.colour;
    shade.weights = std::span<const float>(pose.weights.data(), 8);
    shade.cullBias = pose.weights[16];
    std::vector<Vertex> actual;
    iconVertices(mesh, shade, kOffsetX, kOffsetY, actual);
    if (expected.size() != actual.size()) {
        std::fprintf(stderr, "%s seed %llx: %zu vertices from the VU, %zu from iconVertices (mesh %u shapes, %u vertices)\n", label.c_str(), static_cast<unsigned long long>(seed),
                     expected.size(), actual.size(), mesh.shapes, mesh.vertexCount);
        return false;
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (same(expected[i], actual[i])) continue;
        std::fprintf(stderr, "%s seed %llx vertex %zu (mesh %u shapes, %u vertices)\n  VU   %s\n  new  %s\n", label.c_str(), static_cast<unsigned long long>(seed), i, mesh.shapes,
                     mesh.vertexCount, hex(expected[i]).c_str(), hex(actual[i]).c_str());
        return false;
    }
    Totals& t = g_totals[mesh.shapes];
    ++t.cases;
    t.vertices += expected.size();
    t.dropped += mesh.vertexCount - expected.size();
    if (expected.empty()) ++t.empty;
    return true;
}

IconMesh randomMesh(Random& r, uint32_t shapes) {
    IconMesh mesh;
    mesh.shapes = shapes;
    mesh.flags = r.below(16);
    uint32_t count = 1 + r.below(r.chance(8) ? 400 : 100);
    if (!r.chance(5)) count = (count + 2) / 3 * 3;
    mesh.vertexCount = count;
    const bool fullRange = r.chance(3);
    const auto sample = [&](int32_t limit) { return static_cast<int16_t>(fullRange ? int32_t(r.below(65536)) - 32768 : int32_t(r.below(uint32_t(2 * limit + 1))) - limit); };
    for (uint32_t v = 0; v < count; ++v) {
        for (uint32_t s = 0; s < shapes; ++s)
            for (int k = 0; k < 3; ++k) mesh.positions.push_back(sample(r.chance(4) ? 20000 : 3000));
        for (int k = 0; k < 3; ++k) mesh.normals.push_back(sample(4096));
        for (int k = 0; k < 2; ++k) mesh.uvs.push_back(sample(4096));
        for (int k = 0; k < 4; ++k) mesh.colours.push_back(r.chance(4) ? (r.chance(2) ? 255 : 0) : uint8_t(r.below(256)));
    }
    return mesh;
}

IconMesh meshOf(const assets::Ico& ico) {
    IconMesh mesh;
    mesh.shapes = ico.shapes;
    mesh.flags = ico.flags;
    mesh.vertexCount = ico.vertexCount;
    mesh.positions = ico.positions;
    mesh.normals = ico.normals;
    mesh.uvs = ico.uvs;
    mesh.colours = ico.colours;
    return mesh;
}

struct Source {
    std::string name;
    assets::Ico ico;
};

std::vector<Source> loadIcons(const std::filesystem::path& resources, size_t& fromResources, size_t& fromCard) {
    std::vector<Source> out;
    const assets::AssetSet set = assets::decodeFolder(resources);
    const assets::Asset* container = set.find("ICOIMAGE");
    if (container) {
        const assets::IconImage image = assets::decodeIconImage(container->data);
        for (size_t i = 0; i < image.icons.size(); ++i) out.push_back({"resource " + std::string(assets::kIconNames[i]), image.icons[i]});
    }
    fromResources = out.size();
    if (!std::filesystem::exists(kCard)) return out;
    std::string error;
    const std::optional<assets::MemoryCard> card = assets::MemoryCard::open(kCard, &error);
    if (!card) {
        std::printf("card: %s\n", error.c_str());
        return out;
    }
    IconSlots reader;
    size_t saves = 0, files = 0;
    for (const assets::DirEntry& save : card->readDir("/")) {
        if (!save.directory || save.name == "." || save.name == "..") continue;
        ++saves;
        for (const assets::DirEntry& file : card->readDir("/" + save.name)) {
            if (file.directory || file.length < assets::kIcoHeaderBytes) continue;
            ++files;
            const std::optional<assets::Bytes> bytes = card->readFile("/" + save.name, file.name);
            if (!bytes) continue;
            try {
                out.push_back({"card " + save.name + "/" + file.name, assets::parseIco(reader.receive(*bytes), bytes->size())});
            } catch (const std::exception&) {
            }
        }
    }
    fromCard = out.size() - fromResources;
    std::printf("card: %zu saves, %zu files tried, %zu icons\n", saves, files, fromCard);
    return out;
}

}

int main(int argc, char** argv) {
    const std::filesystem::path resources = argc > 1 ? argv[1] : "Resources";
    size_t fromResources = 0, fromCard = 0;
    std::vector<Source> icons;
    try {
        icons = loadIcons(resources, fromResources, fromCard);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "icons: %s\n", e.what());
        return 1;
    }
    CHECK(fromResources == 16);

    std::map<uint32_t, uint64_t> realBySource;
    uint64_t realCases = 0;
    for (size_t i = 0; i < icons.size(); ++i) {
        const IconMesh mesh = meshOf(icons[i].ico);
        for (uint64_t view = 0; view < 4; ++view) {
            for (uint64_t w = 0; w < 4; ++w) {
                const uint64_t seed = 0x1c0000u + i * 64 + view * 4 + w;
                Random r{seed};
                Pose pose = sanePose(r);
                if (view == 3) pose.world = rotation(r, r.range(1.0f, 4.0f), {0, 0, r.range(100.0f, 400.0f), 1.0f});
                for (float& x : pose.weights) x = 0;
                for (size_t s = 0; s < mesh.shapes && s < 8; ++s) pose.weights[s] = w == 0 ? (s == 0 ? 1.0f : 0.0f) : w == 1 ? r.unit() : w == 2 ? r.range(-1.0f, 2.0f) : 1.0f / float(mesh.shapes);
                pose.weights[16] = w == 3 ? 0.5f : 0.0f;
                if (!compare(icons[i].name, seed, mesh, pose)) return 1;
                ++realCases;
            }
        }
        if (mesh.shapes != 1 && mesh.shapes != 2 && mesh.shapes != 4 && mesh.shapes != 6 && mesh.shapes != 8) std::printf("note: %s has %u shapes, which the VU programs do not run\n", icons[i].name.c_str(), mesh.shapes);
        ++realBySource[mesh.shapes];
    }
    std::printf("real icons: %zu from Resources/ICOIMAGE, %zu from the memory card; %llu cases\n", fromResources, fromCard, static_cast<unsigned long long>(realCases));
    for (const auto& [shapes, count] : realBySource) std::printf("  %u shapes: %llu icons\n", shapes, static_cast<unsigned long long>(count));
    std::map<uint32_t, Totals> real = g_totals;
    g_totals.clear();

    for (const uint32_t shapes : {1u, 2u, 4u, 6u, 8u}) {
        for (int i = 0; i < kRandomCasesPerShape; ++i) {
            const uint64_t seed = (uint64_t(shapes) << 32) | uint32_t(i);
            Random r{seed};
            const Pose pose = i % 3 == 0 ? wildPose(r) : sanePose(r);
            const IconMesh mesh = randomMesh(r, shapes);
            if (!compare("random", seed, mesh, pose)) return 1;
        }
    }
    for (const uint32_t shapes : {1u, 2u, 4u, 6u, 8u}) {
        const Totals& t = g_totals[shapes];
        const Totals& rt = real[shapes];
        std::printf("%u shapes: random %llu cases, %llu vertices compared, %llu dropped by the cull, %llu cases fully culled; real %llu cases, %llu vertices, %llu dropped\n", shapes,
                    static_cast<unsigned long long>(t.cases), static_cast<unsigned long long>(t.vertices), static_cast<unsigned long long>(t.dropped),
                    static_cast<unsigned long long>(t.empty), static_cast<unsigned long long>(rt.cases), static_cast<unsigned long long>(rt.vertices),
                    static_cast<unsigned long long>(rt.dropped));
    }
    std::printf("IconVerticesTest: ok\n");
    return 0;
}
