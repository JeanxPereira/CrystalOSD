#pragma once
#include <functional>
#include <memory>

#include "App/Screens/Screen.hpp"

namespace app {

enum class BootPhase { Opening, Gap, Clock, ToBrowser, Browser, FromBrowser };

struct ModuleHooks {
    std::function<std::unique_ptr<FrameSource>()> makeBrowser;
    std::function<void()> clockRestarts;
    std::function<void()> handOffBegins;
    uint32_t toBrowserFrames = 5;
    uint32_t fromBrowserFrames = 5;
};

class BootChain : public FrameSource {
public:
    BootChain(std::unique_ptr<FrameSource> opening, std::unique_ptr<FrameSource> clock, int gapFrames);
    BootChain(const BootChain&) = delete;
    BootChain& operator=(const BootChain&) = delete;

    void setModules(ModuleHooks hooks) { m_hooks = std::move(hooks); }
    void startInBrowser();
    void jumpToClock();

    void step() override;
    scene::Frame& frame() override { return *m_active; }
    bool done() const override { return false; }
    void setWidth(int32_t width) override;

    BootPhase phase() const { return m_phase; }
    const char* name() const;
    FrameSource& opening() { return *m_opening; }
    FrameSource& clock() { return *m_clock; }
    FrameSource* browser() { return m_browser.get(); }

private:
    void blank();

    std::unique_ptr<FrameSource> m_opening, m_clock, m_browser;
    ModuleHooks m_hooks;
    int m_gap = 0, m_gapLeft = 0;
    uint32_t m_handOffLeft = 0;
    int32_t m_width = scene::kLayoutWidth;
    BootPhase m_phase = BootPhase::Opening;
    scene::Frame m_frame;
    scene::Frame* m_active = &m_frame;
};

}
