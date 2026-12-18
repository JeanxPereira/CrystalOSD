#include "Scene/Text/VectorFont.hpp"

#include <stb_truetype.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <thread>

#include "Scene/Text/Font.hpp"

namespace scene {

namespace {

constexpr float kPixelsPerUnit = 0.028065425f;
constexpr float kBaseline = 31.2573f;
constexpr std::array<float, 6> kFillLevels{0.0f, 0.11f, 0.35f, 0.64f, 0.89f, 1.0f};

struct Point {
    float x, y;
};

struct Outline {
    std::vector<std::vector<Point>> contours;
    float left = 0, right = 0, top = 0, bottom = 0;
};

Point bezier(Point a, Point b, Point c, float t) {
    const float u = 1.0f - t;
    return {u * u * a.x + 2 * u * t * b.x + t * t * c.x, u * u * a.y + 2 * u * t * b.y + t * t * c.y};
}

Point bezier(Point a, Point b, Point c, Point d, float t) {
    const float u = 1.0f - t;
    return {u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x, u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y};
}

int steps(std::initializer_list<Point> controls) {
    float length = 0;
    for (auto at = controls.begin(); at + 1 != controls.end(); ++at) length += std::hypot((at + 1)->x - at->x, (at + 1)->y - at->y);
    return std::clamp(static_cast<int>(std::ceil(length * static_cast<float>(kVectorScale) / 3.0f)), 4, 64);
}

std::optional<Outline> outlineOf(const stbtt_fontinfo& info, int glyph) {
    stbtt_vertex* shape = nullptr;
    const int count = stbtt_GetGlyphShape(&info, glyph, &shape);
    if (count <= 0) return std::nullopt;
    Outline out;
    const auto place = [](float x, float y) { return Point{x * kPixelsPerUnit, -y * kPixelsPerUnit}; };
    for (int i = 0; i < count; ++i) {
        const stbtt_vertex& v = shape[i];
        if (v.type == STBTT_vmove) {
            out.contours.emplace_back();
            out.contours.back().push_back(place(v.x, v.y));
        } else if (!out.contours.empty()) {
            std::vector<Point>& contour = out.contours.back();
            const Point from = contour.back(), to = place(v.x, v.y);
            if (v.type == STBTT_vcurve) {
                const Point control = place(v.cx, v.cy);
                const int n = steps({from, control, to});
                for (int k = 1; k < n; ++k) contour.push_back(bezier(from, control, to, static_cast<float>(k) / static_cast<float>(n)));
            } else if (v.type == STBTT_vcubic) {
                const Point first = place(v.cx, v.cy), second = place(v.cx1, v.cy1);
                const int n = steps({from, first, second, to});
                for (int k = 1; k < n; ++k) contour.push_back(bezier(from, first, second, to, static_cast<float>(k) / static_cast<float>(n)));
            }
            contour.push_back(to);
        }
    }
    stbtt_FreeShape(&info, shape);
    bool first = true;
    for (const std::vector<Point>& contour : out.contours)
        for (const Point& p : contour) {
            if (first) out.left = out.right = p.x, out.top = out.bottom = p.y;
            first = false;
            out.left = std::min(out.left, p.x);
            out.right = std::max(out.right, p.x);
            out.top = std::min(out.top, p.y);
            out.bottom = std::max(out.bottom, p.y);
        }
    if (first) return std::nullopt;
    return out;
}

// The middle of the console glyph's fill, from the columns it covers (partly at its two ends).
std::optional<float> fillCentre(const Font& font, const Glyph& glyph) {
    const std::array<Rgba, 16> table = font.table(*glyph.block);
    std::vector<float> column(static_cast<size_t>(glyph.block->width), 0.0f);
    for (int32_t y = 0; y < glyph.block->height; ++y)
        for (int32_t x = 0; x < glyph.block->width; ++x) {
            const Rgba& c = table[static_cast<size_t>(font.pixel(glyph, x, y))];
            if (c[3] == 0 || c[0] == 0) continue;
            const size_t level = std::min<size_t>(5, (static_cast<size_t>(c[0]) + 25) / 51);
            column[static_cast<size_t>(x)] = std::max(column[static_cast<size_t>(x)], kFillLevels[level]);
        }
    int32_t first = -1, last = -1;
    for (int32_t x = 0; x < glyph.block->width; ++x)
        if (column[static_cast<size_t>(x)] > 0.05f) {
            if (first < 0) first = x;
            last = x;
        }
    if (first < 0) return std::nullopt;
    return (static_cast<float>(first) + (1.0f - column[static_cast<size_t>(first)]) + static_cast<float>(last) + column[static_cast<size_t>(last)]) / 2.0f;
}

// Signed distance (positive inside) from (x, y) to the outline, with the non-zero winding rule.
float distanceAt(const Outline& outline, Point at) {
    float nearest = 1e9f;
    int winding = 0;
    for (const std::vector<Point>& contour : outline.contours) {
        for (size_t i = 0, n = contour.size(); i < n; ++i) {
            const Point a = contour[i], b = contour[(i + 1) % n];
            const float dx = b.x - a.x, dy = b.y - a.y;
            const float length2 = dx * dx + dy * dy;
            const float t = length2 > 0 ? std::clamp(((at.x - a.x) * dx + (at.y - a.y) * dy) / length2, 0.0f, 1.0f) : 0.0f;
            const float px = a.x + t * dx - at.x, py = a.y + t * dy - at.y;
            nearest = std::min(nearest, px * px + py * py);
            const float side = (b.x - a.x) * (at.y - a.y) - (at.x - a.x) * (b.y - a.y);
            if (a.y <= at.y) {
                if (b.y > at.y && side > 0) ++winding;
            } else if (b.y <= at.y && side < 0) {
                --winding;
            }
        }
    }
    const float distance = std::sqrt(nearest);
    return winding != 0 ? distance : -distance;
}

}

VectorAtlas buildVectorAtlas(std::span<const uint8_t> fontFile, const Font& console) {
    stbtt_fontinfo info;
    if (fontFile.empty() || !stbtt_InitFont(&info, fontFile.data(), stbtt_GetFontOffsetForIndex(fontFile.data(), 0))) throw std::runtime_error("vector font: the font file is not readable");
    if (console.blocks().empty()) throw std::runtime_error("vector font: the console font has no block");
    const FontBlock& block = console.blocks().front();

    struct Job {
        int32_t code = 0;
        Outline outline;
        float centre = 0;
        size_t slot = 0;
    };
    std::vector<Job> jobs;
    for (int32_t code = 0x21; code <= 0xff; ++code) {
        if (code > 0x7e && code < 0xa1) continue;
        const std::optional<Glyph> glyph = console.glyph(code);
        if (!glyph || glyph->block != &block) continue;
        const int index = stbtt_FindGlyphIndex(&info, code);
        if (index == 0) continue;
        const std::optional<float> centre = fillCentre(console, *glyph);
        std::optional<Outline> outline = outlineOf(info, index);
        if (!centre || !outline) continue;
        jobs.push_back({code, std::move(*outline), *centre, jobs.size()});
    }

    const int32_t cellWidth = (block.width + 2 * kVectorPad) * kVectorScale, cellHeight = (block.height + 2 * kVectorPad) * kVectorScale;
    const int32_t columns = std::max<int32_t>(1, static_cast<int32_t>(std::ceil(std::sqrt(static_cast<float>(jobs.size())))));
    const int32_t rows = std::max<int32_t>(1, (static_cast<int32_t>(jobs.size()) + columns - 1) / columns);
    VectorAtlas atlas;
    atlas.width = static_cast<uint32_t>(columns * cellWidth);
    atlas.height = static_cast<uint32_t>(rows * cellHeight);
    atlas.pixels.assign(size_t(atlas.width) * atlas.height, 0);
    atlas.slots.assign(256, {});

    const auto paint = [&](Job& job) {
        const int32_t slotX = static_cast<int32_t>(job.slot) % columns * cellWidth, slotY = static_cast<int32_t>(job.slot) / columns * cellHeight;
        const float shiftX = job.centre - (job.outline.left + job.outline.right) / 2.0f;
        for (std::vector<Point>& contour : job.outline.contours)
            for (Point& p : contour) p = {p.x + shiftX, p.y + kBaseline};
        job.outline.left += shiftX;
        job.outline.right += shiftX;
        job.outline.top += kBaseline;
        job.outline.bottom += kBaseline;
        const float reach = kVectorRange;
        for (int32_t y = 0; y < cellHeight; ++y) {
            const float cy = (static_cast<float>(y) + 0.5f) / static_cast<float>(kVectorScale) - static_cast<float>(kVectorPad);
            if (cy < job.outline.top - reach || cy > job.outline.bottom + reach) continue;
            uint8_t* row = atlas.pixels.data() + size_t(slotY + y) * atlas.width + static_cast<size_t>(slotX);
            for (int32_t x = 0; x < cellWidth; ++x) {
                const float cx = (static_cast<float>(x) + 0.5f) / static_cast<float>(kVectorScale) - static_cast<float>(kVectorPad);
                if (cx < job.outline.left - reach || cx > job.outline.right + reach) continue;
                const float d = distanceAt(job.outline, {cx, cy});
                row[x] = static_cast<uint8_t>(std::clamp(std::lround(static_cast<float>(kVectorOnEdge) + d * 255.0f / kVectorRange), 0l, 255l));
            }
        }
    };
    std::atomic<size_t> next{0};
    const auto work = [&] {
        for (size_t i = next++; i < jobs.size(); i = next++) paint(jobs[i]);
    };
    std::vector<std::thread> threads;
    const unsigned count = std::max(1u, std::min(std::thread::hardware_concurrency(), 8u));
    for (unsigned t = 1; t < count; ++t) threads.emplace_back(work);
    work();
    for (std::thread& t : threads) t.join();

    for (const Job& job : jobs) {
        VectorSlot& slot = atlas.slots[static_cast<size_t>(job.code)];
        slot.x = static_cast<float>(static_cast<int32_t>(job.slot) % columns * cellWidth + kVectorPad * kVectorScale);
        slot.y = static_cast<float>(static_cast<int32_t>(job.slot) / columns * cellHeight + kVectorPad * kVectorScale);
        slot.present = true;
    }
    return atlas;
}

}
