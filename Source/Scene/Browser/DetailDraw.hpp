#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "Scene/Browser/Detail.hpp"
#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Program/ProgramImage.hpp"

namespace scene::browser {

constexpr int32_t kDetailAreaX = 248;
constexpr int32_t kDetailAreaWidth = 368;

enum class Placement { Centre, Line, Right };

struct DetailConstants {
    std::array<std::array<int32_t, 3>, 2> colours{};
    float headerRatio = 0, dateRatio = 0, sizeRatio = 0;
    std::array<float, 8> titleRatios{};
    float centreScale = 1, lineScale = 1, rightScale = 1;
    float hintStep = 0, hintStepPal = 0;
    std::array<float, 7> wrap{};

    static DetailConstants load(const ProgramImage& program);
};

struct DetailView {
    int32_t count = 0;
    bool pal = false;
    int32_t shade = 0;
    bool fading = false;
    int32_t brightness = 0;
    int32_t state = -1;
    int32_t selected = 0;
    int32_t aspect = 0;
    std::string name;
    int32_t size = -1;
    bool sizeZero = false;
    int32_t sub = 0;
    int32_t hint = -1;
    int32_t answer = 0;
    float hintPhase = 0;
    std::string target;
};

struct DetailString {
    std::string text;
    Placement placement = Placement::Centre;
    int32_t x = 0, y = 0;
    std::array<int32_t, 4> colour{};
    float ratio = 1;
    bool operator==(const DetailString&) const = default;
};

struct DetailText {
    std::vector<DetailString> strings;
    int32_t alpha = 0;
    int32_t titleSize = 0;
    bool options = false;
    float hintPhase = 0;
};

using OsdString = std::function<std::string(int32_t)>;
using MeasureText = std::function<int32_t(const std::string&, float)>;

int32_t detailFull(bool pal);
int32_t detailCounterStep(int32_t count, int32_t step, bool pal);
int32_t detailBlend(int32_t count, int32_t transparency, bool pal);
template <class A>
int32_t detailTextAlpha(int32_t count, bool pal, bool fading, int32_t brightness);
int32_t detailShadeStep(int32_t shade, int32_t state, int32_t sub);
std::string detailSizeText(int32_t kb, const OsdString& string);
std::string detailName(const std::string& name, const MeasureText& measure, float ratio);
template <class A>
DetailText detailText(const DetailPage& page, const DetailView& view, const DetailConstants& constants, const OsdString& string, const MeasureText& measure);
void advanceTimers(DetailPage& page, bool pal);

}
