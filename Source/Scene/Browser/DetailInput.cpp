#include "Scene/Browser/DetailInput.hpp"

#include <algorithm>

#include "Scene/Browser/Dialog.hpp"
#include "Scene/Browser/DetailDraw.hpp"

namespace scene::browser {

namespace {

constexpr uint32_t kOtherRouteFlags = 0x10020;
constexpr int32_t kKindDeviceList = 14;
constexpr uint16_t kSoundMove = 6, kSoundClose = 10, kSoundEnter = 4;
constexpr int32_t kSizeFrames = 2;

}

// HDD OSD 0x251DA0: counter = clamp(counter + step, 0, 24) per slot, the step not doubled while 0x310CEC is 0.
void GuideRamp::advance() {
    for (size_t i = 0; i < m_counters.size(); ++i) m_counters[i] = std::clamp(m_counters[i] + m_steps[i], 0, kGuideFull);
}

// HDD OSD 0x255058..0x2550F0: mode 1 for kind 0, mode 0 for the flags 0x10020 or kind 14, else no page.
std::optional<int32_t> detailMode(const SaveRecord& record) {
    if (record.kind == 0) return 1;
    if ((record.flags & static_cast<int32_t>(kOtherRouteFlags)) != 0 || record.kind == kKindDeviceList) return 0;
    return std::nullopt;
}

// HDD OSD 0x25119C..0x2512C8: 127 * (base - c) / base while not negative, base 15 (PAL 12).
int32_t detailHeaderAlpha(int32_t count, bool pal) {
    const int32_t base = pal ? 12 : 15;
    return std::max(127 * (base - count) / base, 0);
}

// HDD OSD 0x254778: view mode 2, the guide reset by 0x251CF8, step 1 and counter 1; 0x2425E8 zeroes the selection and shade.
void DetailFlow::open(DetailPage page, GuideRamp& guide) {
    m_page = std::move(page);
    m_view = kViewDetail;
    guide.reset();
    m_step = 1;
    m_count = 1;
    m_selection = 0;
    m_shade = 0;
    m_state = kOptionIdle;
    m_sub = 0;
    m_hint = -1;
    m_hintPhase = 0;
    m_sizeZero = false;
    m_sizeWait = -1;
    m_host = nullptr;
    m_events = {};
}

// HDD OSD 0x2497B8: a card save's size is queued as the size job; it is set a few frames later (0x23D910).
void DetailFlow::bind(const OptionHost* host, int32_t slot, const SaveRecord& record) {
    m_host = host;
    m_slot = slot;
    m_record = record;
    m_sizeWait = host && host->sizeKb && m_page && m_page->size < 0 ? kSizeFrames : -1;
}

void DetailFlow::resolveSize() {
    m_sizeWait = -1;
    if (!m_page || !m_host || !m_host->sizeKb) return;
    m_page->size = m_host->sizeKb(m_slot, m_record);
    m_record.sizeKb = m_page->size;
    m_events.size = m_page->size;
}

// HDD OSD 0x242228 and 0x241FF8 with the option state -1, mode 0, no hint and the page not leaving.
void DetailFlow::input(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds) {
    if (m_view != kViewDetail) return;
    if (m_count < detailFull(pal)) {
        if (m_count == 0) {
            m_view = kViewGrid;
            m_step = 0;
            m_state = kOptionIdle;
            m_page.reset();
        }
        return;
    }
    if (!m_page) return;
    if (m_state != kOptionIdle) {
        const Step step = m_state == kOptionDelete ? remove(pad, pal, guide, sounds)
                        : m_state == kOptionRename ? rename(pad, guide)
                                                   : copyMove(pad, pal, guide, sounds);
        if (step.back) idle(guide);
        if (step.close) {
            idle(guide);
            m_step = -1;
        }
        return;
    }
    const int32_t n = static_cast<int32_t>(m_page->options.size());
    std::vector<int32_t>& timers = m_page->timers;
    const auto zero = [&](int32_t row) {
        if (row >= 0 && row < static_cast<int32_t>(timers.size())) timers[static_cast<size_t>(row)] = 0;
    };
    if (n > 0 && (pad.repeating & (browserpad::Up | browserpad::Down))) {
        zero(m_selection);
        if (pad.repeating & browserpad::Up) m_selection = m_selection - 1 < 0 ? n - 1 : m_selection - 1;
        else m_selection = m_selection + 1 < n ? m_selection + 1 : 0;
        zero(m_selection);
        browserSend(sounds, kSoundMove);
    }
    if (guide.gate(kGuideEnter) && (pad.pressed & browserpad::Cross)) {
        browserSend(sounds, kSoundEnter);
        if (n > 0) begin(m_page->options[static_cast<size_t>(m_selection)], guide);
        return;
    }
    if (guide.gate(kGuideBack) && (pad.pressed & browserpad::Circle)) {
        browserSend(sounds, kSoundClose);
        m_step = -1;
        guide.reset();
    }
}

// HDD OSD 0x253488 (the counter) and 0x252300..0x252364 (the ramp in view mode 2, after its counters).
void DetailFlow::tail(bool pal, GuideRamp& guide) {
    if (m_sizeWait > 0 && --m_sizeWait == 0) resolveSize();
    m_count = detailCounterStep(m_count, m_step, pal);
    m_shade = detailShadeStep(m_shade, m_state, 0);
    guide.advance();
    if (m_view == kViewDetail && m_count == detailFull(pal) && m_state == kOptionIdle) {
        guide.enable(kGuideEnter);
        guide.enable(kGuideBack);
        guide.disable(kGuideOptions);
    }
}

void DetailFlow::advanceTimers(bool pal) {
    if (m_page) browser::advanceTimers(*m_page, pal);
}

}
