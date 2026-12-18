#pragma once
#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "App/ConsoleTime.hpp"
#include "App/Debug/DebugPanel.hpp"
#include "App/Debug/Profile.hpp"
#include "App/Host/HostInputs.hpp"
#include "App/Host/Input.hpp"
#include "App/Host/PanelConfig.hpp"
#include "App/Host/SettingsStore.hpp"
#include "App/Options.hpp"
#include "App/Screens/BootChain.hpp"
#include "App/Screens/OpeningScreen.hpp"
#include "App/SoakScript.hpp"
#include "App/StartupAssets.hpp"
#include "Assets/IconImage.hpp"
#include "Audio/LiveAudio.hpp"
#include "Render/Device.hpp"
#include "Render/NativeRenderer.hpp"
#include "Scene/Clock/Clock.hpp"
#include "Scene/Cold/ColdStart.hpp"
#include "Scene/Program/ProgramData.hpp"

namespace app {

// CrystalOSD.exe: startup, the boot chain, the 59.94 Hz loop with its panel, the golden run and the final reports.
class App {
public:
    explicit App(Options options);
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    int run();

private:
    using SystemClock = std::chrono::system_clock;

    bool prepareHost();
    bool openWindow();
    void runSession();
    void releaseSession();

    void createRenderer();
    void createColdAssets();
    void loadVectorFont();
    void initImGui();
    void restorePanel();
    void startAudio();
    void openTrace();

    SystemClock::time_point wallNow() const { return m_fixedNow ? *m_fixedNow : SystemClock::now(); }
    scene::ConsoleSettings settings() const;
    void setConsoleTo(const scene::DateWords& rtc);

    void queueSounds(const std::vector<scene::SoundCommand>& sounds);
    void clockThreadStarts();
    void clockSetsUp(bool forced);
    scene::Frame stepClock();
    void startClock(bool wide, std::optional<uint32_t> randState);
    std::unique_ptr<FrameSource> makeClockScreen();
    void attachModules();
    void buildBoot();
    template <typename Done>
    void settle(const Done& done);
    void startChain();
    void startAtClock();
    std::string screenKey() const;
    void produce();

    void runGolden();
    void runLoop();
    bool pollEvents();
    void chooseFrameWidth();
    void applyPanelTime();
    void advanceLogic(double delta);
    void updateInfo();
    void drawPanel();
    bool presentFrame(Uint64 now);
    void applyPanelRequests();
    void shoot(const std::string& name);
    double refreshRate() const;
    void report();

    Options m_options;
    StartupAssets m_assets;
    StoredSettings m_storedAtStart;
    CardPaths m_cards;
    bool m_save = false;
    const std::chrono::time_zone* m_hostZone = nullptr;
    SDL_Window* m_window = nullptr;
    int m_code = 0;

    std::unique_ptr<render::Device> m_device;
    std::unique_ptr<render::NativeRenderer> m_renderer;
    VkFormat m_swapchainFormat = VK_FORMAT_UNDEFINED;
    bool m_smoothTextures = false;
    bool m_browserTextures = false;
    std::shared_ptr<const assets::IconImage> m_browserIcons;

    std::shared_ptr<const scene::ProgramData> m_programData;
    std::shared_ptr<const scene::Font> m_font;
    std::optional<scene::ColdAssets> m_coldAssets;
    scene::ClockInputs m_clockInputs;
    std::unique_ptr<scene::Clock> m_clock;
    scene::FrameInputs m_inputs;

    PanelState m_panel;
    std::filesystem::path m_panelConfig;
    PanelConfig m_savedPanel;
    PanelInfo m_info;
    SystemClock::duration m_offset{};
    std::optional<SystemClock::time_point> m_fixedNow;
    SystemClock::time_point m_goldenStart;
    uint64_t m_goldenTicks = 0;
    scene::ConsoleSettings m_coldSettings;
    Bindings m_bindings = Bindings::defaults();
    PadReader m_reader;
    std::map<SDL_JoystickID, SDL_Gamepad*> m_gamepads;
    scene::ConfigItems m_items{};
    std::vector<std::string> m_visited;
    bool m_soakFailed = false;
    bool m_adjustExpected = false, m_adjustFailed = false;
    int m_adjustWrites = 0;
    int32_t m_yearOutside = 0;
    std::optional<int32_t> m_pendingYear;
    scene::Frame m_frame;
    scene::Frame m_previousFrame;
    int32_t m_frameWidth = scene::kLayoutWidth;
    bool m_fresh = false;
    bool m_vectorLoaded = false, m_vectorShown = false;
    uint64_t m_logicFrames = 0;
    std::unique_ptr<audio::LiveAudio> m_audio;
    uint32_t m_threadStartIn = 0;
    std::ofstream m_trace;
    BootPhase m_lastPhase = BootPhase::Opening;
    bool m_emptyWarned = false;
    bool m_clockThreadDone = false;
    bool m_clockEnded = false, m_clockStarted = false;
    std::optional<uint32_t> m_nextRand;
    uint32_t m_setUpIn = 0;
    bool m_bootClockForced = false;
    std::unique_ptr<BootChain> m_chain;
    OpeningScreen* m_bootOpening = nullptr;
    Profile m_profile;

    std::string m_screenshotName;
    std::vector<SoakStep> m_script;
    size_t m_scriptNext = 0;

    Uint64 m_begun = 0, m_last = 0, m_lastPresent = 0;
    double m_owed = 0;
    uint64_t m_presented = 0;
    uint64_t m_intervals = 0, m_uneven = 0;
    double m_intervalSum = 0, m_intervalWorst = 0;
    float m_fps = 0;
};

}
