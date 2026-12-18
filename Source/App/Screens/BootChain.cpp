#include "App/Screens/BootChain.hpp"

#include "Scene/Opening/Flat.hpp"

namespace app {

BootChain::BootChain(std::unique_ptr<FrameSource> opening, std::unique_ptr<FrameSource> clock, int gapFrames)
    : m_opening(std::move(opening)), m_clock(std::move(clock)), m_gap(gapFrames), m_gapLeft(gapFrames) {}

const char* BootChain::name() const {
    switch (m_phase) {
    case BootPhase::Opening: return "opening";
    case BootPhase::Gap: return "black gap";
    case BootPhase::Clock: return "clock";
    case BootPhase::ToBrowser: return "to browser";
    case BootPhase::Browser: return "browser";
    case BootPhase::FromBrowser: return "from browser";
    }
    return "";
}

void BootChain::startInBrowser() {
    m_opening.reset();
    m_browser = m_hooks.makeBrowser();
    m_browser->setWidth(m_width);
    m_phase = BootPhase::Browser;
}

void BootChain::setWidth(int32_t width) {
    m_width = width;
    if (m_opening) m_opening->setWidth(width);
    m_clock->setWidth(width);
    if (m_browser) m_browser->setWidth(width);
}

void BootChain::jumpToClock() {
    m_opening.reset();
    m_phase = BootPhase::Clock;
}

void BootChain::blank() {
    m_active = &m_frame;
    m_frame = {};
    m_frame.width = m_width;
    m_frame.left = scene::layoutLeft(m_width);
    m_frame.textureSet = scene::TextureSet::Opening;
    m_frame.depthBits = 24;
    scene::DrawList list(m_frame, true);
    scene::opening::Flat::scissor(list, m_width);
}

void BootChain::step() {
    switch (m_phase) {
    case BootPhase::Opening:
        m_opening->step();
        m_active = &m_opening->frame();
        if (m_opening->done()) m_phase = m_gap > 0 ? BootPhase::Gap : BootPhase::Clock;
        return;
    case BootPhase::Gap:
        blank();
        if (--m_gapLeft == 0) m_phase = BootPhase::Clock;
        return;
    case BootPhase::Clock:
        m_clock->step();
        m_active = &m_clock->frame();
        if (m_clock->done() && m_hooks.makeBrowser) {
            m_phase = BootPhase::ToBrowser;
            m_handOffLeft = m_hooks.toBrowserFrames;
        }
        return;
    case BootPhase::ToBrowser:
        blank();
        if (--m_handOffLeft == 0) {
            m_browser = m_hooks.makeBrowser();
            m_browser->setWidth(m_width);
            m_phase = BootPhase::Browser;
        }
        return;
    case BootPhase::Browser:
        m_browser->step();
        m_active = &m_browser->frame();
        if (m_browser->done()) {
            m_phase = BootPhase::FromBrowser;
            m_handOffLeft = m_hooks.fromBrowserFrames;
        }
        return;
    case BootPhase::FromBrowser:
        if (m_handOffLeft == m_hooks.fromBrowserFrames && m_hooks.handOffBegins) m_hooks.handOffBegins();
        blank();
        if (--m_handOffLeft == 0) {
            m_browser.reset();
            if (m_hooks.clockRestarts) m_hooks.clockRestarts();
            m_phase = BootPhase::Clock;
        }
        return;
    }
}

}
