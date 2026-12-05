#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "Scene/Browser/Detail.hpp"
#include "Scene/Browser/Options.hpp"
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
    void bind(const OptionHost* host, int32_t slot, const SaveRecord& record);
    void input(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds);
    void tail(bool pal, GuideRamp& guide);
    void advanceTimers(bool pal);
    OptionEvents takeEvents() { return std::exchange(m_events, {}); }

    const DetailPage* page() const { return m_page ? &*m_page : nullptr; }
    int32_t count() const { return m_count; }
    int32_t selection() const { return m_selection; }
    int32_t state() const { return m_state; }
    int32_t shade() const { return m_shade; }
    int32_t sub() const { return m_sub; }
    int32_t hint() const { return m_hint; }
    int32_t answer() const { return m_answer; }
    int32_t target() const { return m_target; }
    float hintPhase() const { return m_hintPhase; }
    void setHintPhase(float phase) { m_hintPhase = phase; }
    bool sizeZero() const { return m_sizeZero; }

private:
    struct Step {
        bool back = false;
        bool close = false;
    };
    void begin(int32_t option, GuideRamp& guide);
    Step copyMove(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds);
    Step remove(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds);
    Step rename(const PadWords& pad, GuideRamp& guide);
    bool confirm(const PadWords& pad, uint32_t moves, std::vector<SoundCommand>& sounds);
    void idle(GuideRamp& guide);
    void startJob(bool ok);
    bool jobDone();
    void resolveSize();
    void setHint(int32_t id);

    int32_t m_view = kViewGrid;
    int32_t m_count = 0;
    int32_t m_step = 0;
    int32_t m_selection = 0;
    int32_t m_state = kOptionIdle;
    int32_t m_shade = 0;
    std::optional<DetailPage> m_page;
    const OptionHost* m_host = nullptr;
    int32_t m_slot = 0;
    SaveRecord m_record;
    int32_t m_sub = 0;
    int32_t m_hint = -1;
    int32_t m_answer = 0;
    int32_t m_wait = 0;
    int32_t m_target = -1;
    int32_t m_job = 0;
    int32_t m_chosen = 0;
    OptionProbe m_probe;
    bool m_jobOk = true;
    bool m_overwrite = false;
    bool m_chime = false;
    bool m_sizeZero = false;
    int32_t m_sizeWait = -1;
    float m_hintPhase = 0;
    OptionEvents m_events;
};

}
