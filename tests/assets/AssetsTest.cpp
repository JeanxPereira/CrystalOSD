#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <stb_image.h>

#include "../Check.hpp"
#include "Assets/ClockTextures.hpp"
#include "Assets/ElfImage.hpp"
#include "Assets/Expand.hpp"
#include "Assets/ImageCipher.hpp"
#include "Assets/Program.hpp"
#include "Assets/Resources.hpp"
#include "Assets/Romdir.hpp"
#include "Scene/Clock/Rods.hpp"

namespace fs = std::filesystem;
using assets::Bytes;
using assets::View;

namespace {

bool equalBytes(View a, View b, const std::string& what) {
    if (a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size()) == 0) return true;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    std::fprintf(stderr, "%s: %zu vs %zu bytes, first difference at %zu\n", what.c_str(), a.size(), b.size(), at);
    return false;
}

// Literal-only Expand stream: {u32 size, then per 30 bytes a zero flag word and the bytes}.
Bytes literalStream(View raw, uint32_t size) {
    Bytes out{uint8_t(size), uint8_t(size >> 8), uint8_t(size >> 16), uint8_t(size >> 24)};
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i % 30 == 0) out.insert(out.end(), 4, 0);
        out.push_back(raw[i]);
    }
    return out;
}

void put32(Bytes& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) b[at + size_t(i)] = uint8_t(v >> (8 * i));
}

// A ROMDIR image: `lead` bytes of RESET data (0, or the BIOS's boot code), the directory (RESET, ROMDIR, EXTINFO, the
// members), then each member at a multiple of 16.
Bytes romdirImage(const std::vector<std::pair<std::string, Bytes>>& members, uint32_t lead = 0) {
    const uint32_t directory = uint32_t((members.size() + 4) * 16);
    Bytes out(lead + directory, 0);
    std::vector<std::pair<std::string, uint32_t>> entries{{"RESET", lead}, {"ROMDIR", directory}, {"EXTINFO", 0}};
    for (const auto& [name, data] : members) entries.push_back({name, uint32_t(data.size())});
    for (size_t i = 0; i < entries.size(); ++i) {
        std::memcpy(out.data() + lead + 16 * i, entries[i].first.data(), entries[i].first.size());
        put32(out, lead + 16 * i + 12, entries[i].second);
    }
    for (const auto& [name, data] : members) {
        out.resize((out.size() + 15) / 16 * 16, 0);
        out.insert(out.end(), data.begin(), data.end());
    }
    return out;
}

// The ten TEXC* members, each a literal stream of the bytes its form needs (a pattern).
std::vector<std::pair<std::string, Bytes>> clockMembers(std::string_view wrongSize = {}) {
    std::vector<std::pair<std::string, Bytes>> members;
    for (const auto& info : assets::kClockTextures) {
        Bytes raw(assets::rawTextureSize(info.form, info.width, info.height));
        for (size_t i = 0; i < raw.size(); ++i) raw[i] = uint8_t(i * 7 + info.width);
        if (info.name == wrongSize) raw.push_back(0);
        members.push_back({std::string(info.name), literalStream(raw, uint32_t(raw.size()))});
    }
    for (const auto& info : assets::kOpeningTextures) {
        Bytes raw(assets::rawTextureSize(info.form, info.width, info.height));
        for (size_t i = 0; i < raw.size(); ++i) raw[i] = uint8_t(i * 5 + info.height);
        members.push_back({std::string(info.name), literalStream(raw, uint32_t(raw.size()))});
    }
    return members;
}

// A minimal EE ELF: one loadable segment of `size` bytes at `address`.
Bytes tinyElf(uint32_t address, uint32_t size) {
    Bytes elf(0x100 + size, 0);
    std::memcpy(elf.data(), "\x7f" "ELF\x01\x01\x01", 7);
    put32(elf, 24, address);
    put32(elf, 28, 52);
    elf[42] = 32;
    elf[44] = 1;
    put32(elf, 52, 1);
    put32(elf, 56, 0x100);
    put32(elf, 60, address);
    put32(elf, 68, size);
    put32(elf, 72, size);
    return elf;
}

// Runs `work` and reports a failure unless it returns or throws std::runtime_error.
template <class F>
bool survives(F&& work, size_t& threw) {
    try {
        work();
    } catch (const std::runtime_error&) {
        ++threw;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "not a runtime_error: %s\n", e.what());
        return false;
    }
    return true;
}

bool throwsRuntime(const std::function<void()>& work) {
    try {
        work();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

uint32_t g_seed = 12345;
uint32_t nextRandom() { return g_seed = g_seed * 1664525u + 1013904223u; }
const Bytes kText{'h', 'e', 'l', 'l', 'o'};
const Bytes kMatch{10, 0, 0, 0, 0x40, 0, 0, 0, 'a', 0xc0, 0x00, 'b', 'c', 'd'};

int robustExpand() {

    // Expand: literals, one match, a match before the output (the model throws there too), sizes out of bounds.
    const Bytes& text = kText;
    const Bytes& match = kMatch;
    CHECK(assets::expand(literalStream(text, 5)).out == text);
    CHECK((assets::expand(match).out == Bytes{'a', 'a', 'a', 'a', 'a', 'a', 'a', 'b', 'c', 'd'}));
    const Bytes before{4, 0, 0, 0, 0x80, 0, 0, 0, 0x00, 0x00};
    CHECK(throwsRuntime([&] { (void)assets::expand(before); }));
    CHECK(throwsRuntime([&] { (void)assets::expand(Bytes{0xff, 0xff, 0xff, 0x7f, 0, 0, 0, 0, 1}); }));
    CHECK(throwsRuntime([&] { (void)assets::expand(literalStream(text, 5), 0, 4); }));

    return 0;
}

int robustRomdir() {
    const Bytes& text = kText;
    const Bytes& match = kMatch;
    // ROMDIR: a tiny directory, every prefix and byte flips.
    const Bytes tiny = romdirImage({{"MEMBER", literalStream(text, 5)}});
    CHECK(assets::romdirStart(tiny) == 0);
    CHECK(assets::romdirEntries(tiny, 0).size() == 4);
    size_t threw = 0, runs = 0;
    for (size_t n = 0; n <= tiny.size(); ++n, ++runs) {
        const View prefix = View(tiny).first(n);
        CHECK(survives([&] {
            const int64_t start = assets::romdirStart(prefix);
            if (start < 0) return;
            for (const auto& e : assets::romdirEntries(prefix, size_t(start)))
                if (e.name == "MEMBER") (void)assets::expand(assets::romdirMember(prefix, assets::romdirEntries(prefix, size_t(start)), e.name));
        }, threw));
    }
    for (size_t n = 0; n <= match.size(); ++n, ++runs) CHECK(survives([&] { (void)assets::expand(View(match).first(n)); }, threw));
    for (int k = 0; k < 4000; ++k, ++runs) {
        Bytes flipped = (k & 1) ? tiny : match;
        flipped[nextRandom() % flipped.size()] ^= uint8_t(1 + nextRandom() % 255);
        CHECK(survives([&] {
            const int64_t start = assets::romdirStart(flipped);
            if (start >= 0) (void)assets::romdirEntries(flipped, size_t(start));
            (void)assets::expand(flipped);
        }, threw));
    }
    std::printf("robust: ROMDIR and Expand, %zu runs on prefixes and flips, %zu refused, none crashed\n", runs, threw);

    return 0;
}

int robustDecode(const fs::path& scratch) {
    // decodeFolder on a synthetic TEXIMAGE: the textures come out; wrong sizes, prefixes and flips are refused cleanly.
    const fs::path folder = scratch / "folder";
    const Bytes texImage = romdirImage(clockMembers());
    assets::writeFile(folder / "TEXIMAGE", texImage);
    const assets::AssetSet synthetic = assets::decodeFolder(folder);
    CHECK(synthetic.assets.size() == 19 && synthetic.find("TEXOREF")->data.size() == 128 * 128 * 4 && synthetic.find("TEXCKABE")->data.size() == 128 * 128 * 4);
    assets::writeFile(scratch / "wrong" / "TEXIMAGE", romdirImage(clockMembers("TEXCNAVI")));
    CHECK(throwsRuntime([&] { (void)assets::decodeFolder(scratch / "wrong"); }));
    // A program that is not HDD OSD 1.10U beside a plain TEXIMAGE: the textures alone.
    assets::writeFile(folder / assets::kProgramName, tinyElf(0x00200000, 0x200000));
    const assets::AssetSet foreign = assets::decodeFolder(folder);
    CHECK(foreign.find("TEXCFLOW") && !foreign.find("PROGRAM") && !foreign.find("RODMESH"));
    fs::remove(folder / assets::kProgramName);
    size_t threw = 0, runs = 0;
    const fs::path cut = scratch / "cut";
    for (size_t n = 0; n <= texImage.size(); n += (n < 2048 ? 1 : 131), ++runs) {
        assets::writeFile(cut / "TEXIMAGE", View(texImage).first(n));
        CHECK(survives([&] { (void)assets::decodeFolder(cut); }, threw));
    }
    for (int k = 0; k < 300; ++k, ++runs) {
        Bytes flipped = texImage;
        flipped[nextRandom() % 2048] ^= uint8_t(1 + nextRandom() % 255);
        assets::writeFile(cut / "TEXIMAGE", flipped);
        CHECK(survives([&] { (void)assets::decodeFolder(cut); }, threw));
    }
    std::printf("robust: decodeFolder, %zu runs on prefixes and flips, %zu refused, none crashed\n", runs, threw);

    return 0;
}

int robustExtract(const fs::path& scratch) {
    // extractBios: every target is checked before any is written.
    const Bytes bios = romdirImage({{"SNDIMAGE", Bytes(40, 1)}, {"TEXIMAGE", Bytes(24, 2)}}, 0x40);
    assets::writeFile(scratch / "bios.bin", bios);
    assets::writeFile(scratch / "target" / "TEXIMAGE", Bytes{9});
    CHECK(throwsRuntime([&] { (void)assets::extractBios(scratch / "bios.bin", scratch / "target"); }));
    CHECK(!fs::exists(scratch / "target" / "SNDIMAGE"));
    CHECK(assets::extractBios(scratch / "bios.bin", scratch / "clean").size() == 2);
    CHECK(assets::readFile(scratch / "clean" / "SNDIMAGE") == Bytes(40, 1));
    std::printf("robust: extractBios refuses before writing anything\n");
    return 0;
}

// Each part runs whatever the others give, so every failure shows.
int robust(const fs::path& scratch) {
    fs::remove_all(scratch);
    int failed = 0;
    failed += robustExpand();
    failed += robustRomdir();
    failed += robustDecode(scratch / "decode");
    failed += robustExtract(scratch / "extract");
    std::printf("robust: %d of 6 parts failed\n", failed);
    return failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: AssetsTest <scratch>\n");
        return 1;
    }
    try {
        return robust(argv[1]);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "exception: %s\n", e.what());
        return 1;
    }
}
