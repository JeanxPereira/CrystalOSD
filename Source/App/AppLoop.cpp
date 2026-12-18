#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "App/App.hpp"
#include "App/Debug/Png.hpp"
#include "App/Host/OutputShape.hpp"
#include "Core/Log.hpp"
#include "Scene/Interpolate.hpp"

namespace app {

namespace {

constexpr double kStep = 1001.0 / 60000.0;
// A 4K window supersampled fits; past this side the targets would take more memory than the picture is worth.
constexpr uint32_t kLargestSupersampled = 8192;

}

// One present per logic frame, the loop sleeping until the next step is due: FIFO then shows every logic
// frame for the same number of refreshes. Presenting as fast as the loop wakes (2 frames in flight, so in
// bursts) showed the 59.94 Hz frames for uneven runs of refreshes, a judder.
void App::runLoop() {
    bool running = true;
    while (running) {
        if (!pollEvents()) running = false;
        const Uint64 now = SDL_GetTicksNS();
        const double elapsed = double(now - m_begun) * 1e-9, delta = double(now - m_last) * 1e-9;
        m_last = now;
        if (delta > 0) m_fps = m_fps * 0.95f + float(1.0 / delta) * 0.05f;
        if (m_options.soak > 0) {
            while (m_scriptNext < m_script.size() && elapsed >= m_script[m_scriptNext].at) m_script[m_scriptNext++].act();
            if (elapsed >= m_options.soak) running = false;
        }

        applyPanelTime();
        chooseFrameWidth();
        advanceLogic(delta);
        m_panel.step = false;
        const double sincePresent = double(now - m_lastPresent) * 1e-9;
        const bool everyRefresh = m_panel.graphics.smoothMotion && !m_panel.paused;
        if (!everyRefresh && (m_panel.paused ? sincePresent < kStep : !m_fresh)) {
            const double wait = m_panel.paused ? kStep - sincePresent : kStep - m_owed;
            SDL_DelayPrecise(static_cast<Uint64>(std::max(0.0, wait) * 1e9));
            continue;
        }

        updateInfo();
        drawPanel();
        if (!presentFrame(now)) continue;
        applyPanelRequests();
    }
}

bool App::pollEvents() {
    bool open = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            if (SDL_Gamepad* pad = SDL_OpenGamepad(event.gdevice.which)) m_gamepads[event.gdevice.which] = pad;
        }
        if (!ImGui::GetIO().WantCaptureKeyboard || event.type != SDL_EVENT_KEY_DOWN) feed(m_reader, m_bindings, event);
        if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            const auto found = m_gamepads.find(event.gdevice.which);
            if (found != m_gamepads.end()) {
                SDL_CloseGamepad(found->second);
                m_gamepads.erase(found);
            }
        }
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) open = false;
    }
    return open;
}

void App::chooseFrameWidth() {
    int width = 0, height = 0;
    if (SDL_GetWindowSizeInPixels(m_window, &width, &height) && width > 0 && height > 0) m_frameWidth = frameWidthFor(m_panel, {uint32_t(width), uint32_t(height)});
}

void App::applyPanelTime() {
    if (m_panel.setTime) {
        scene::DateWords wanted = consoleNow(wallNow() + m_offset, settings()).local;
        wanted[3] = m_panel.time[0], wanted[4] = m_panel.time[1], wanted[5] = m_panel.time[2];
        setConsoleTo(scene::rtcOf(wanted, scene::zoneOf(settings())));
        m_panel.setTime = false;
    }
    if (m_panel.localTime) {
        m_offset = {};
        m_panel.localTime = false;
    }
}

void App::advanceLogic(double delta) {
    if (m_panel.paused) {
        m_owed = 0;
        if (m_panel.step) produce();
    } else {
        m_owed += std::min(delta, 0.25);
        for (int n = 0; m_owed >= kStep; ++n) {
            m_owed -= kStep;
            if (n < 4) produce();
        }
    }
}

void App::updateInfo() {
    const scene::ClockTime shownTime = clockTime(wallNow() + m_offset, settings());
    char text[64];
    std::snprintf(text, sizeof text, "%02d:%02d:%02d", shownTime.hours, shownTime.minutes, shownTime.seconds);
    m_info.clock = text;
    if (m_chain && m_chain->phase() != BootPhase::Clock) {
        m_info.screen = m_chain->name();
        if (m_bootOpening) {
            m_info.counter = m_bootOpening->counter();
            m_info.stage = m_bootOpening->stage();
            m_info.cameraZ = m_bootOpening->cameraZ();
            if (const scene::opening::HandOff* h = m_bootOpening->handOff()) m_info.handOff = "module " + std::to_string(h->module) + ", execute type " + std::to_string(h->executeAppType);
            m_info.sounds = m_bootOpening->sounds().size();
        }
    }
    m_info.logicFrames = m_logicFrames;
    m_info.phase = m_chain ? m_chain->name() : "clock";
    m_info.lastError = core::Log::get().lastError();
    m_info.audioAvailable = bool(m_audio);
    if (m_audio) {
        const audio::LiveAudioStats& a = m_audio->stats();
        char line[160];
        std::snprintf(line, sizeof line, "%s, queue %u..%u frames, %llu underruns, %llu overruns, peak %u", a.failed ? "stopped" : a.deviceOpen ? "device open" : "no device",
                      a.minQueuedFrames == UINT32_MAX ? 0u : a.minQueuedFrames, a.maxQueuedFrames, static_cast<unsigned long long>(a.underruns),
                      static_cast<unsigned long long>(a.overruns), a.peak);
        m_info.audio = line;
    }
    if (!m_chain || m_chain->phase() == BootPhase::Clock) m_info.screen = m_visited.empty() ? "" : m_visited.back();
    m_info.pad = m_inputs.menu.pad;
    m_info.framesPerSecond = m_fps;
    m_info.validationErrors = m_device->validationErrors();
}

void App::drawPanel() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    app::drawPanel(m_panel, m_info);
    ImGui::Render();
    if (!m_panelConfig.empty() && !ImGui::IsAnyItemActive() && lastingOf(m_panel) != m_savedPanel) {
        m_savedPanel = lastingOf(m_panel);
        try {
            writePanelConfig(m_panelConfig, m_savedPanel);
        } catch (const std::exception& error) {
            core::log(core::Level::Warn, core::Subsystem::App, "{}", error.what());
        }
    }
}

bool App::presentFrame(Uint64 now) {
    render::Device& device = *m_device;
    render::NativeRenderer& renderer = *m_renderer;
    if (m_font && m_panel.vectorText && !m_vectorLoaded) loadVectorFont();
    const bool vector = m_font && m_panel.vectorText && renderer.hasVectorAtlas();
    renderer.setVectorText(vector);
    if (m_panel.graphics.smoothTextures != m_smoothTextures) {
        m_smoothTextures = m_panel.graphics.smoothTextures;
        renderer.setSmoothTextures(m_smoothTextures);
        m_fresh = true;
    }
    if (vector != m_vectorShown) {
        m_vectorShown = vector;
        m_fresh = true;
    }
    if (m_font && m_frame.textureSet != scene::TextureSet::Opening) renderer.setGlyphCache(*m_font, m_frame);
    auto context = device.beginFrame();
    if (!context) {
        SDL_Delay(10);
        return false;
    }
    const VkExtent2D window = device.swapchainExtent();
    const int32_t frameWidth = m_frame.width;
    const Placement placed = placementFor(m_panel, {window.width, window.height}, frameWidth);
    Size size = outputFor(m_panel, {window.width, window.height}, frameWidth);
    if (m_panel.graphics.supersampled && size.width * 2 <= kLargestSupersampled && size.height * 2 <= kLargestSupersampled) size = {size.width * 2, size.height * 2};
    const render::NativeOutput output{size.width, size.height, m_panel.samples, m_panel.graphics.deepColour};
    if (!(output == renderer.output())) {
        renderer.configure(output);
        m_fresh = true;
    }
    m_info.outputWidth = output.width;
    m_info.outputHeight = output.height;
    const std::string profileScreen = m_options.profile ? screenKey() : std::string();
    const bool between = m_panel.graphics.smoothMotion && !m_panel.paused;
    if (m_fresh || between) {
        const Uint64 recordStart = SDL_GetTicksNS();
        if (between) renderer.record(context->cmd, scene::interpolate(m_previousFrame, m_frame, static_cast<float>(std::clamp(m_owed / kStep, 0.0, 1.0))));
        else renderer.record(context->cmd, m_frame);
        if (m_options.profile) m_profile.add(profileScreen, Stage::Record, double(SDL_GetTicksNS() - recordStart) * 1e-6);
    }
    const Uint64 presentStart = SDL_GetTicksNS();
    const bool newFrame = m_fresh;
    m_fresh = false;
    renderer.present(context->cmd, context->image, context->view, device.swapchainFormat(), window, m_panel.shown, {{placed.x, placed.y}, {placed.width, placed.height}});

    VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    colour.imageView = context->view;
    colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colour.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea = {{0, 0}, device.swapchainExtent()};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &colour;
    vkCmdBeginRendering(context->cmd, &rendering);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), context->cmd);
    vkCmdEndRendering(context->cmd);
    device.endFrame(*context);
    if (m_options.profile) m_profile.add(profileScreen, Stage::Present, double(SDL_GetTicksNS() - presentStart) * 1e-6);
    ++m_presented;
    const Uint64 shown = now;
    if (newFrame && !m_panel.paused && m_presented > 1) {
        const double interval = double(shown - m_lastPresent) * 1e-9;
        ++m_intervals;
        m_intervalSum += interval;
        m_intervalWorst = std::max(m_intervalWorst, std::fabs(interval - kStep));
        m_uneven += std::fabs(interval - kStep) > 0.002;
    }
    m_lastPresent = shown;
    return true;
}

void App::applyPanelRequests() {
    if (m_panel.skipOpening && m_chain && m_bootOpening && (m_chain->phase() == BootPhase::Opening || m_chain->phase() == BootPhase::Gap)) {
        m_panel.skipOpening = false;
        m_bootOpening = nullptr;
        startClock(false, std::nullopt);
        clockThreadStarts();
        m_chain->jumpToClock();
        m_lastPhase = m_chain->phase();
        produce();
    }
    if (m_panel.restartOpening) {
        m_panel.restartOpening = false;
        m_visited.clear();
        m_lastPhase = BootPhase::Opening;
        buildBoot();
        m_logicFrames = 0;
        produce();
    }
    if (m_panel.screenshot || !m_screenshotName.empty()) {
        shoot(m_screenshotName.empty() ? "clock" : m_screenshotName);
        m_panel.screenshot = false;
        m_screenshotName.clear();
    }
}

void App::shoot(const std::string& name) {
    const render::NativeOutput& out = m_renderer->output();
    std::vector<uint8_t> rgba = m_renderer->readTarget(m_panel.shown);
    for (size_t i = 3; i < rgba.size(); i += 4) rgba[i] = 255;
    const std::filesystem::path path = m_options.screenshots / (name + "-" + std::to_string(out.width) + "x" + std::to_string(out.height) + "-msaa" + std::to_string(out.samples) + ".png");
    writePng(path, out.width, out.height, rgba);
    m_info.lastScreenshot = path.string();
    std::printf("screenshot: %s\n", m_info.lastScreenshot.c_str());
}

double App::refreshRate() const {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(m_window));
    return mode ? double(mode->refresh_rate) : 0.0;
}

void App::report() {
    if (m_audio) std::printf("%s\n", m_audio->finish().c_str());
    vkDeviceWaitIdle(m_device->device());
    if (!m_options.isGolden()) {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }
    if (m_options.soak > 0)
        std::printf("soak: %.1f s, %llu frames presented, %llu logic frames, %u validation errors\n", m_options.soak,
                    static_cast<unsigned long long>(m_presented), static_cast<unsigned long long>(m_logicFrames), m_device->validationErrors());
    if (m_options.soak > 0)
        std::printf("display %.2f Hz; %llu present intervals, mean %.3f ms (step %.3f ms), %llu off by more than 2 ms, worst off by %.3f ms\n", refreshRate(),
                    static_cast<unsigned long long>(m_intervals), m_intervals ? m_intervalSum / double(m_intervals) * 1e3 : 0.0, kStep * 1e3,
                    static_cast<unsigned long long>(m_uneven), m_intervalWorst * 1e3);
    if (m_options.soak > 0 && m_clock && m_clock->menus()) {
        std::string list;
        for (const std::string& name : m_visited) list += (list.empty() ? "" : ", ") + name;
        std::printf("screens visited: %s\n", list.c_str());
        if (m_soakFailed) {
            std::fprintf(stderr, "soak: mode 3, leaving or screen code 9999 seen\n");
            m_code = 1;
        }
        if (m_adjustExpected && (m_adjustWrites != 1 || m_adjustFailed)) {
            std::fprintf(stderr, "soak: Clock Adjustment wrote %d times (one expected, none for the cancel) or the edited year was not shown next frame\n", m_adjustWrites);
            m_code = 1;
        }
    }
    if (m_options.profile) std::printf("%s", m_profile.table().c_str());
    if (m_device->validationErrors() != 0) m_code = 1;
}

}
