#include <format>
#include <functional>

#include "App/App.hpp"
#include "App/Screens/BrowserScreen.hpp"
#include "App/Screens/ClockScreen.hpp"
#include "App/Screens/Screens.hpp"
#include "App/NativeFrames.hpp"
#include "Assets/ClockTextures.hpp"
#include "Core/Log.hpp"

namespace app {

namespace {

class FunctionScreen : public FrameSource {
public:
    FunctionScreen(std::function<scene::Frame()> step, std::function<bool()> done) : m_step(std::move(step)), m_done(std::move(done)) {}
    void step() override { m_frame = m_step(); }
    scene::Frame& frame() override { return m_frame; }
    bool done() const override { return m_done(); }

private:
    std::function<scene::Frame()> m_step;
    std::function<bool()> m_done;
    scene::Frame m_frame;
};

const char* phaseName(BootPhase phase) {
    switch (phase) {
    case BootPhase::Opening: return "opening";
    case BootPhase::Gap: return "black gap";
    case BootPhase::Clock: return "clock";
    case BootPhase::ToBrowser: return "to browser";
    case BootPhase::Browser: return "browser";
    case BootPhase::FromBrowser: return "from browser";
    }
    return "";
}

}

void App::queueSounds(const std::vector<scene::SoundCommand>& sounds) {
    if (!m_audio) return;
    for (const scene::SoundCommand& c : sounds) m_audio->queue({c.id, c.a1, c.a2, c.a3}, c.carriedA2, c.carriedA3);
}

void App::clockThreadStarts() {
    if (m_clockThreadDone) return;
    m_clockThreadDone = true;
    m_setUpIn = scene::kClockInitFrames;
    std::vector<scene::SoundCommand> sounds;
    scene::clockThreadStart(sounds);
    queueSounds(sounds);
}

void App::clockSetsUp(bool forced) {
    if (forced) return;
    std::vector<scene::SoundCommand> sounds;
    scene::clockSetUp(sounds);
    queueSounds(sounds);
}

scene::Frame App::stepClock() {
    const SystemClock::time_point now = wallNow() + m_offset;
    scene::Frame produced;
    if (m_pendingYear) {
        if (clockItems(now, settings()).year != *m_pendingYear) m_adjustFailed = true;
        m_pendingYear.reset();
    }
    if (const scene::MenusState* menus = m_clock->menus()) {
        const int32_t level = menus->page.level;
        if (level != 1) {
            const scene::ClockItems local = clockItems(wallNow() + m_offset, settings());
            m_yearOutside = local.year;
            m_items[6] = local.year, m_items[7] = local.month, m_items[8] = local.day, m_items[9] = local.hour, m_items[10] = local.minute, m_items[11] = local.second;
        }
        m_inputs.menu.pad = m_reader.frame();
        m_inputs.menu.rtcMirror = consoleNow(now, settings()).rtc;
        m_inputs.configItems = m_items;
    }
    m_clock->setWidth(m_frameWidth);
    produced = m_clock->frame(m_inputs);
    queueSounds(m_clock->sounds());
    if (const auto& saved = m_clock->externals().settings; saved && m_inputs.menu.settings && *saved != *m_inputs.menu.settings) {
        m_inputs.menu.settings = saved;
        const auto keep = [&](StoredSettings& stored) {
            stored.timeFormat = saved->timeFormat;
            stored.summerTime = saved->summerTime;
            stored.dateFormat = saved->dateFormat;
        };
        keep(m_storedAtStart);
        if (m_save) {
            try {
                StoredSettings stored = readStored(m_options.settings);
                keep(stored);
                writeStored(m_options.settings, stored);
            } catch (const std::exception& error) {
                core::log(core::Level::Error, core::Subsystem::Clock, "settings not saved: {}", error.what());
            }
        }
    }
    if (const auto& written = m_clock->rtcWrite()) {
        setConsoleTo(*written);
        ++m_adjustWrites;
        m_pendingYear = m_clock->items()[6];
        if (*m_pendingYear != m_yearOutside + 1) m_adjustFailed = true;
        if (m_save) {
            try {
                StoredSettings stored = readStored(m_options.settings);
                stored.clockOffset = std::chrono::duration_cast<std::chrono::seconds>(m_offset).count();
                writeStored(m_options.settings, stored);
                m_storedAtStart.clockOffset = stored.clockOffset;
            } catch (const std::exception& error) {
                core::log(core::Level::Error, core::Subsystem::Clock, "settings not saved: {}", error.what());
            }
        }
    }
    if (const scene::MenusState* menus = m_clock->menus()) {
        m_items = m_clock->items();
        const Screen screen = screenOf(*menus, m_clock->state().menuRamp);
        if (m_visited.empty() || m_visited.back() != screenName(screen)) m_visited.push_back(screenName(screen));
        if (m_clock->state().mode == 3 || m_clock->state().scene.leaving != 0 || menus->screenCode == 9999) m_soakFailed = true;
    }
    if (m_clock->state().mode == 3 && m_clock->state().overlayLevel == 0) m_clockEnded = true;
    scene::fillTime(m_inputs);
    m_inputs.threadStep = true;
    nextFrame(m_inputs);
    return produced;
}

void App::startClock(bool wide, std::optional<uint32_t> randState) {
    StoredSettings stored = m_storedAtStart;
    if (m_clockStarted) stored.clockOffset = std::chrono::duration_cast<std::chrono::seconds>(m_offset).count();
    scene::ColdInputs cold = hostInputs({m_options.pal, m_options.language, m_options.aspect}, wallNow(), stored, *m_hostZone);
    if (stored.clockOffset && !cold.clockOffset) core::log(core::Level::Warn, core::Subsystem::Clock, "clockOffset {} s puts the clock outside 2000..2099: dropped", *stored.clockOffset);
    m_offset = std::chrono::seconds(cold.clockOffset.value_or(0));
    core::log(core::Level::Info, core::Subsystem::Clock, "start: console RTC {:04}-{:02}-{:02} {:02}:{:02}:{:02}, offset {} s", cold.rtc.year, cold.rtc.month, cold.rtc.day,
              cold.rtc.hour, cold.rtc.minute, cold.rtc.second, cold.clockOffset.value_or(0));
    cold.wide = wide;
    if (randState) cold.randState = *randState;
    m_nextRand = cold.randState;
    for (int draw = 0; draw < 7; ++draw) *m_nextRand = *m_nextRand * 0x41C64E6Du + 12345u;
    m_clockStarted = true;
    scene::ColdStartOut start = scene::coldStart(*m_coldAssets, cold);
    m_clockInputs = std::move(start.clock);
    m_clockInputs.passNames = m_device->labels() || !m_options.traceFile.empty();
    m_clock = std::make_unique<scene::Clock>(m_clockInputs);
    m_inputs = start.frame;
    m_coldSettings = m_inputs.menu.settings ? *m_inputs.menu.settings : scene::ConsoleSettings{};
    firstFrame(m_inputs);
    m_inputs.threadStep = false;
    m_items = m_clockInputs.menus->items;
}

std::unique_ptr<FrameSource> App::makeClockScreen() {
    return std::make_unique<FunctionScreen>(
        [this] {
            if (!m_clock) {
                if (!m_clockStarted && m_bootOpening) startClock(true, m_bootOpening->randState());
                else startClock(false, m_nextRand);
            }
            return stepClock();
        },
        [this] { return m_clockEnded; });
}

void App::attachModules() {
    ModuleHooks hooks;
    hooks.fromBrowserFrames = scene::browser::kHandOffFrames(m_options.pal);
    hooks.toBrowserFrames = scene::browser::kHandOffFrames(m_options.pal);
    hooks.makeBrowser = [this]() -> std::unique_ptr<FrameSource> {
        BrowserText text;
        if (m_browserTextures && m_coldAssets->font) {
            scene::ColdInputs cold = hostInputs({m_options.pal, m_options.language, m_options.aspect}, wallNow(), m_storedAtStart, *m_hostZone);
            text.font = m_coldAssets->font;
            text.textData = m_coldAssets->text;
            text.menuData = m_coldAssets->menus;
            text.data = std::shared_ptr<const scene::browser::BrowserData>(m_programData, &m_programData->browser);
            text.inputs = scene::coldStart(*m_coldAssets, cold).clock.text;
            text.icons = m_browserIcons;
        }
        return std::make_unique<BrowserScreen>(m_options.pal, m_cards, text);
    };
    hooks.handOffBegins = [this] { clockSetsUp(false); };
    hooks.clockRestarts = [this] {
        m_clock.reset();
        m_clockEnded = false;
    };
    m_chain->setModules(std::move(hooks));
}

void App::buildBoot() {
    scene::opening::BootOptions boot;
    auto opening = std::make_unique<OpeningScreen>(boot, m_programData->opening);
    m_bootOpening = opening.get();
    m_bootClockForced = boot.clockForced;
    m_clockThreadDone = false;
    m_setUpIn = 0;
    m_threadStartIn = 0;
    queueSounds(m_bootOpening->startCommands());
    m_clock.reset();
    m_clockStarted = false;
    m_chain = std::make_unique<BootChain>(std::move(opening), makeClockScreen(), scene::opening::kFramesToClock);
    attachModules();
}

template <typename Done>
void App::settle(const Done& done) {
    for (int n = 0; !done() && n < 2000; ++n) {
        const SystemClock::time_point now = wallNow() + m_offset;
        m_inputs.time = clockTime(now, settings());
        m_inputs.items = clockItems(now, settings());
        stepClock();
    }
}

void App::startChain() {
    if (m_options.boot) {
        buildBoot();
    } else if (m_options.browser) {
        m_chain = std::make_unique<BootChain>(nullptr, makeClockScreen(), 0);
        attachModules();
        m_chain->startInBrowser();
        m_lastPhase = m_chain->phase();
        std::printf("start: Browser\n");
    } else {
        startAtClock();
    }
}

void App::startAtClock() {
    startClock(false, std::nullopt);
    settle([&] { return m_clock->state().mode == 0 && m_clock->menus()->mainMenu.ramp.state == 2; });
    if (m_options.clockStart) {
        const auto run = [&](int count) {
            int n = 0;
            settle([&] { return n++ >= count; });
        };
        const auto tap = [&](PadButton button) {
            const uint32_t bit = bitOf(button);
            m_reader.down(0, bit);
            run(6);
            m_reader.up(0, bit);
            run(1);
        };
        tap(PadButton::Down);
        tap(PadButton::Cross);
        settle([&] { return m_clock->menus()->page.ramp.state == 2; });
        tap(PadButton::Square);
        settle([&] { return m_clock->state().menuRamp.state == 2; });
        if (m_audio) m_audio->discardPending();
    }
    clockThreadStarts();
    std::printf("start: frame %d, mode %d, menu ramp state %d\n", m_clock->state().counter, m_clock->state().mode, m_clock->state().menuRamp.state);
    m_chain = std::make_unique<BootChain>(nullptr, makeClockScreen(), 0);
    attachModules();
    m_chain->jumpToClock();
    m_lastPhase = m_chain->phase();
}

std::string App::screenKey() const {
    if (m_chain && m_chain->phase() != BootPhase::Clock) return m_chain->name();
    return m_visited.empty() ? "clock" : m_visited.back();
}

void App::produce() {
    const Uint64 produceStart = SDL_GetTicksNS();
    std::swap(m_previousFrame, m_frame);
    const SystemClock::time_point now = wallNow() + m_offset;
    m_inputs.time = clockTime(now, settings());
    m_inputs.items = clockItems(now, settings());
    core::Log::get().setFrame(m_logicFrames);
    std::string sent;
    if (m_audio)
        for (const audio::SoundCommand& c : m_audio->drain()) sent += std::format("{}{:x}({},{},{})", sent.empty() ? "" : ",", c.id, c.a1, c.a2, c.a3);
    if (m_setUpIn > 0 && --m_setUpIn == 0) clockSetsUp(m_bootClockForced);
    if (m_threadStartIn > 0 && --m_threadStartIn == 0) clockThreadStarts();
    if (m_chain) {
        m_chain->setWidth(m_frameWidth);
        const BootPhase before = m_chain->phase();
        auto* browserScreen = dynamic_cast<BrowserScreen*>(m_chain->browser());
        if (before == BootPhase::Browser && browserScreen) browserScreen->setPad(m_reader.frame());
        m_chain->step();
        if (auto* stepped = dynamic_cast<BrowserScreen*>(m_chain->browser()))
            for (const IconUpload& upload : stepped->takeIconUploads()) m_renderer->setTexture(scene::TextureSet::Browser, upload.number, assets::kIcoTextureWidth, assets::kIcoTextureHeight, upload.rgba);
        m_frame = std::move(m_chain->frame());
        if (m_chain->phase() != m_lastPhase) {
            const bool booting = m_bootOpening && (m_lastPhase == BootPhase::Opening || m_lastPhase == BootPhase::Gap);
            const scene::opening::HandOff* h = booting ? m_bootOpening->handOff() : nullptr;
            core::log(core::Level::Info, core::Subsystem::Boot, "phase {} -> {}, opening counter {}, hand-off {}", phaseName(m_lastPhase), m_chain->name(), booting ? m_bootOpening->counter() : 0,
                      h ? std::format("module {} execute type {}", h->module, h->executeAppType) : std::string("none"));
            if (booting && m_chain->phase() != BootPhase::Opening) m_threadStartIn = scene::kThreadStartLagFrames;
            m_lastPhase = m_chain->phase();
        }
        if (before == BootPhase::Opening) queueSounds(m_bootOpening->commands());
        if (before == BootPhase::Browser && browserScreen) queueSounds(browserScreen->sounds());
    } else {
        m_frame = stepClock();
    }
    if (m_audio) {
        m_audio->setMuted(m_panel.mute);
        m_audio->setVolume(m_panel.volume);
        m_audio->setInterpolation(m_panel.cleanSound ? audio::spu2::Interpolation::Cubic : audio::spu2::Interpolation::Gauss);
        m_audio->step();
    }
    ++m_logicFrames;
    if (!m_emptyWarned && m_frame.passes.empty() && (!m_chain || m_chain->phase() == BootPhase::Clock)) {
        core::log(core::Level::Warn, core::Subsystem::Clock, "the clock produced a frame with no passes");
        m_emptyWarned = true;
    }
    const double produceMs = double(SDL_GetTicksNS() - produceStart) * 1e-6;
    if (m_trace.is_open()) {
        size_t vertices = 0;
        for (const scene::Pass& pass : m_frame.passes) vertices += pass.vertices.size();
        const bool inClock = !m_chain || m_chain->phase() == BootPhase::Clock;
        const int32_t counter = inClock && m_clock ? m_clock->state().counter : m_bootOpening ? m_bootOpening->counter() : 0;
        m_trace << std::format(R"({{"frame":{},"phase":"{}","counter":{},"screen":"{}","mode":{},"ramp":{},"sent":"{}","queued":{},"passes":{},"vertices":{},"produceMs":{:.3f},"error":"{}"}})",
                               m_logicFrames, m_chain ? m_chain->name() : "clock", counter, inClock && !m_visited.empty() ? m_visited.back() : "", inClock && m_clock ? m_clock->state().mode : -1,
                               inClock && m_clock ? m_clock->state().menuRamp.state : -1, sent, m_audio ? m_audio->queuedFrames() : -1, m_frame.passes.size(), vertices, produceMs, core::Log::get().lastError().empty() ? "" : "yes")
                << '\n';
    }
    m_fresh = true;
    if (m_options.profile) m_profile.add(screenKey(), Stage::Produce, produceMs);
    if (m_fixedNow) {
        ++m_goldenTicks;
        *m_fixedNow = m_goldenStart + std::chrono::duration_cast<SystemClock::duration>(std::chrono::duration<double>(double(m_goldenTicks) * 1001.0 / 60000.0));
    }
}

}
