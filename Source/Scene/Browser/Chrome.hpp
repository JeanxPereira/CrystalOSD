#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Scene/Browser/DetailDraw.hpp"
#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Program/ProgramImage.hpp"
#include "Scene/Text/Text.hpp"

namespace scene::browser {

constexpr int32_t kPageFadeMax(bool pal) { return pal ? 0x15 : 0x1A; }

struct GuideSlot {
    int32_t slot = 0;
    int32_t counter = 0;
    std::string label;
};

struct RightSaveTitle {
    std::string first, second;
    int32_t alpha = 0;
    bool line = false;
};

struct ChromeState {
    int32_t width = 640, height = 224;
    int32_t field = 0;
    int32_t displayIndex = 0;
    bool pal = false;
    int32_t fadeCounter = 0;
    int32_t fadeAlpha = -1;
    int32_t pageFade = 0;
    std::string leftTitle, rightTitle;
    std::optional<RightSaveTitle> saveTitle;
    int32_t dialogCount = 0;
    int32_t dialogKind = 0;
    std::vector<GuideSlot> guide;
    bool videoSwap = true;
};

template <class A>
class Chrome {
public:
    Chrome(std::shared_ptr<const ProgramImage> program, Text<A>& text);
    void background(Frame& frame, const ChromeState& state);
    void overlay(Frame& frame, const ChromeState& state);
    DetailText detail(Frame& frame, const ChromeState& state, const DetailPage& page, const DetailView& view, const DetailConstants& constants);
    Frame frame(const ChromeState& state, const std::function<void(Frame&)>& cards = {});
    static int32_t titleAlpha(int32_t pageFade);
    static int32_t guideAlpha(int32_t counter);

private:
    void saveTitle(const RightSaveTitle& title, const ChromeState& s, TextFrame& text);

    std::shared_ptr<const ProgramImage> m_program;
    Text<A>& m_text;
};

extern template class Chrome<EeArithmetic>;
extern template class Chrome<NativeArithmetic>;

}
