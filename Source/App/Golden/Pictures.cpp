#include "App/Golden/Pictures.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace app {
namespace {

constexpr char kMagic[8] = {'C', 'O', 'S', 'D', 'P', 'I', 'C', '1'};

void put(std::vector<uint8_t>& out, uint32_t value) {
    const size_t at = out.size();
    out.resize(at + 4);
    std::memcpy(out.data() + at, &value, 4);
}

template <class T> bool take(std::ifstream& in, T& value) {
    return static_cast<bool>(in.read(reinterpret_cast<char*>(&value), sizeof value));
}

}

std::optional<PictureTolerance> parseTolerance(const std::string& text) {
    const size_t comma = text.find(',');
    if (comma == std::string::npos) return std::nullopt;
    unsigned channel = 0;
    uint64_t pixels = 0;
    const char* const end = text.data() + text.size();
    const auto [channelEnd, channelError] = std::from_chars(text.data(), text.data() + comma, channel);
    const auto [pixelsEnd, pixelsError] = std::from_chars(text.data() + comma + 1, end, pixels);
    if (channelError != std::errc{} || pixelsError != std::errc{} || channelEnd != text.data() + comma || pixelsEnd != end || channel > 255) return std::nullopt;
    return PictureTolerance{static_cast<uint8_t>(channel), pixels};
}

PictureDifference comparePictures(std::span<const uint8_t> want, std::span<const uint8_t> now, uint8_t channel) {
    if (want.size() != now.size()) return {255, std::max(want.size(), now.size()) / 4};
    PictureDifference difference;
    for (size_t at = 0; at + 3 < want.size(); at += 4) {
        uint32_t pixel = 0;
        for (size_t c = 0; c < 3; ++c) pixel = std::max(pixel, static_cast<uint32_t>(std::abs(int(want[at + c]) - int(now[at + c]))));
        difference.worst = std::max(difference.worst, pixel);
        if (pixel > channel) ++difference.over;
    }
    return difference;
}

PictureDifference comparePicturesCropped(std::span<const uint8_t> want, uint32_t wantWidth, std::span<const uint8_t> now, uint32_t nowWidth, uint32_t left, uint32_t columns, uint32_t firstRow, uint32_t rowCount, uint8_t channel) {
    const size_t rows = wantWidth ? want.size() / 4 / wantWidth : 0;
    if (wantWidth == 0 || now.size() != rows * nowWidth * 4 || want.size() != rows * wantWidth * 4 || columns > wantWidth || size_t(left) + columns > nowWidth || size_t(firstRow) + rowCount > rows) return {255, std::max(want.size(), now.size()) / 4};
    PictureDifference difference;
    for (size_t row = firstRow; row < size_t(firstRow) + rowCount; ++row)
        for (uint32_t column = 0; column < columns; ++column) {
            const size_t a = (row * wantWidth + column) * 4, b = (row * nowWidth + left + column) * 4;
            uint32_t pixel = 0;
            for (size_t c = 0; c < 3; ++c) pixel = std::max(pixel, static_cast<uint32_t>(std::abs(int(want[a + c]) - int(now[b + c]))));
            difference.worst = std::max(difference.worst, pixel);
            if (pixel > channel) ++difference.over;
        }
    return difference;
}

PictureWriter::PictureWriter(std::filesystem::path path, uint32_t width, uint32_t height) : m_previous(size_t(width) * height * 4, 0) {
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    m_out.open(path, std::ios::binary | std::ios::trunc);
    if (!m_out) throw std::runtime_error("pictures: cannot write " + path.string());
    m_out.write(kMagic, sizeof kMagic);
    m_out.write(reinterpret_cast<const char*>(&width), 4);
    m_out.write(reinterpret_cast<const char*>(&height), 4);
}

void PictureWriter::add(std::span<const uint8_t> rgba) {
    if (rgba.size() != m_previous.size()) throw std::runtime_error("pictures: a picture of another size");
    m_packed.clear();
    for (size_t at = 0; at < rgba.size();) {
        size_t equal = at;
        while (equal < rgba.size() && rgba[equal] == m_previous[equal]) ++equal;
        size_t changed = equal;
        for (size_t same = 0; changed < rgba.size() && same < 8; ++changed) same = rgba[changed] == m_previous[changed] ? same + 1 : 0;
        put(m_packed, static_cast<uint32_t>(equal - at));
        put(m_packed, static_cast<uint32_t>(changed - equal));
        m_packed.insert(m_packed.end(), rgba.begin() + equal, rgba.begin() + changed);
        at = changed;
    }
    const uint32_t size = static_cast<uint32_t>(m_packed.size());
    m_out.write(reinterpret_cast<const char*>(&size), 4);
    m_out.write(reinterpret_cast<const char*>(m_packed.data()), size);
    if (!m_out) throw std::runtime_error("pictures: the write failed");
    std::copy(rgba.begin(), rgba.end(), m_previous.begin());
}

PictureReader::PictureReader(std::filesystem::path path) : m_in(path, std::ios::binary) {
    char magic[sizeof kMagic]{};
    if (!m_in.read(magic, sizeof magic) || std::memcmp(magic, kMagic, sizeof kMagic) != 0 || !take(m_in, m_width) || !take(m_in, m_height))
        throw std::runtime_error("pictures: cannot read " + path.string());
    m_previous.assign(size_t(m_width) * m_height * 4, 0);
}

bool PictureReader::next(std::vector<uint8_t>& rgba) {
    uint32_t size = 0;
    if (!take(m_in, size)) return false;
    m_packed.resize(size);
    if (!m_in.read(reinterpret_cast<char*>(m_packed.data()), size)) throw std::runtime_error("pictures: the file ends inside a picture");
    size_t at = 0;
    for (size_t from = 0; from < m_packed.size();) {
        uint32_t equal = 0, changed = 0;
        if (from + 8 > m_packed.size()) throw std::runtime_error("pictures: a broken run");
        std::memcpy(&equal, m_packed.data() + from, 4);
        std::memcpy(&changed, m_packed.data() + from + 4, 4);
        from += 8;
        if (size_t(equal) + changed > m_previous.size() - at || changed > m_packed.size() - from) throw std::runtime_error("pictures: a broken run");
        at += equal;
        std::memcpy(m_previous.data() + at, m_packed.data() + from, changed);
        at += changed;
        from += changed;
    }
    if (at != m_previous.size()) throw std::runtime_error("pictures: a short picture");
    rgba = m_previous;
    return true;
}

}
