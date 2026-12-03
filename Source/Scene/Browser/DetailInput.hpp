#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "Scene/Browser/Detail.hpp"
#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Sound.hpp"

namespace scene::browser {

constexpr int32_t kGuideSlots = 4;
constexpr int32_t kGuideFull = 24;
constexpr int32_t kGuideBack = 1, kGuideEnter = 2, kGuideOptions = 3;
constexpr int32_t kViewGrid = 1, kViewDetail = 2;
constexpr int32_t kOptionIdle = -1;
constexpr uint32_t kDetailHeldStops = 0xf040;

class GuideRamp {
public:
    void enable(int32_t slot) { m_steps[static_cast<size_t>(slot)] = 1; }
    void disable(int32_t slot) { m_steps[static_cast<size_t>(slot)] = -1; }
    void reset() { m_steps.fill(-1); }
    void advance();
    bool gate(int32_t slot) const { return m_steps[static_cast<size_t>(slot)] > 0; }
    int32_t counter(int32_t slot) const { return m_counters[static_cast<size_t>(slot)]; }

private:
    std::array<int32_t, kGuideSlots> m_counters{};
    std::array<int32_t, kGuideSlots> m_steps{-1, -1, -1, -1};
};

std::optional<int32_t> detailMode(const SaveRecord& record);

int32_t detailHeaderAlpha(int32_t count, bool pal);

class DetailFlow {
public:
    bool active() const { return m_view == kViewDetail; }
    void open(DetailPage page, GuideRamp& guide);
    void input(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds);
    void tail(bool pal, GuideRamp& guide);
    void advanceTimers(bool pal);

    const DetailPage* page() const { return m_page ? &*m_page : nullptr; }
    int32_t count() const { return m_count; }
    int32_t selection() const { return m_selection; }
    int32_t state() const { return m_state; }
    int32_t shade() const { return m_shade; }

private:
    int32_t m_view = kViewGrid;
    int32_t m_count = 0;
    int32_t m_step = 0;
    int32_t m_selection = 0;
    int32_t m_state = kOptionIdle;
    int32_t m_shade = 0;
    std::optional<DetailPage> m_page;
};

}
