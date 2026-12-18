#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace app {

struct PictureDifference {
    uint32_t worst = 0;
    uint64_t over = 0;
};

struct PictureTolerance {
    uint8_t channel = 2;
    uint64_t pixels = 0;
    bool accepts(const PictureDifference& difference) const { return difference.over <= pixels; }
};

std::optional<PictureTolerance> parseTolerance(const std::string& text);
PictureDifference comparePictures(std::span<const uint8_t> want, std::span<const uint8_t> now, uint8_t channel);

// The middle of a wider picture against a narrower reference: columns [left, left + columns) of `now` against the first `columns` of `want`, over the rows [firstRow, firstRow + rowCount).
PictureDifference comparePicturesCropped(std::span<const uint8_t> want, uint32_t wantWidth, std::span<const uint8_t> now, uint32_t nowWidth, uint32_t left, uint32_t columns, uint32_t firstRow, uint32_t rowCount, uint8_t channel);

class PictureWriter {
public:
    PictureWriter(std::filesystem::path path, uint32_t width, uint32_t height);
    void add(std::span<const uint8_t> rgba);

private:
    std::ofstream m_out;
    std::vector<uint8_t> m_previous, m_packed;
};

class PictureReader {
public:
    explicit PictureReader(std::filesystem::path path);
    bool next(std::vector<uint8_t>& rgba);
    uint32_t width() const { return m_width; }
    uint32_t height() const { return m_height; }

private:
    std::ifstream m_in;
    uint32_t m_width = 0, m_height = 0;
    std::vector<uint8_t> m_previous, m_packed;
};

}
