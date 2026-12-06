#include <cstdint>
#include <filesystem>
#include <vector>

#include "App/Golden/Pictures.hpp"
#include "../Check.hpp"

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::filesystem::path file = std::filesystem::path(argv[1]) / "pictures-test.pictures";
    std::filesystem::create_directories(file.parent_path());

    const uint32_t width = 16, height = 8;
    std::vector<uint8_t> first(width * height * 4), second, third;
    uint32_t seed = 12345;
    for (uint8_t& byte : first) byte = static_cast<uint8_t>((seed = seed * 1664525u + 1013904223u) >> 24);
    second = first;
    second[40] ^= 0x55;
    second[41] ^= 0x01;
    third = second;

    {
        app::PictureWriter writer(file, width, height);
        writer.add(first);
        writer.add(second);
        writer.add(third);
    }
    {
        app::PictureReader reader(file);
        CHECK(reader.width() == width && reader.height() == height);
        std::vector<uint8_t> got;
        CHECK(reader.next(got) && got == first);
        CHECK(reader.next(got) && got == second);
        CHECK(reader.next(got) && got == third);
        CHECK(!reader.next(got));
    }

    std::vector<uint8_t> now = first;
    app::PictureDifference same = app::comparePictures(first, now, 2);
    CHECK(same.worst == 0 && same.over == 0);

    now[0] = static_cast<uint8_t>(first[0] < 128 ? first[0] + 2 : first[0] - 2);
    now[9] = static_cast<uint8_t>(first[9] < 128 ? first[9] + 3 : first[9] - 3);
    now[10] = static_cast<uint8_t>(first[10] < 128 ? first[10] + 7 : first[10] - 7);
    now[19] = static_cast<uint8_t>(first[19] ^ 0xFF);
    const app::PictureDifference near = app::comparePictures(first, now, 2);
    CHECK(near.worst == 7);
    CHECK(near.over == 1);
    CHECK(app::comparePictures(first, now, 7).over == 0);

    CHECK(app::parseTolerance("2,0").has_value());
    CHECK(app::parseTolerance("3,120")->channel == 3 && app::parseTolerance("3,120")->pixels == 120);
    CHECK(!app::parseTolerance("300,1").has_value());
    CHECK(!app::parseTolerance("x").has_value());
    CHECK(app::PictureTolerance{}.accepts(same));
    CHECK(!app::PictureTolerance{}.accepts(near));
    CHECK((app::PictureTolerance{2, 1}.accepts(near)));
    return 0;
}
