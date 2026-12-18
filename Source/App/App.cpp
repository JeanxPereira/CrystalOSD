#include "App/App.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>

#include "App/ClockAssets.hpp"
#include "Assets/Bytes.hpp"
#include "Assets/ClockTextures.hpp"
#include "Assets/IconImage.hpp"
#include "Core/Log.hpp"

namespace app {

namespace {

// The debug panel's lasting choices: CrystalOSD.cfg beside the executable.
std::filesystem::path panelConfigPath() {
    const char* base = SDL_GetBasePath();
    return (base ? std::filesystem::path(base) : std::filesystem::current_path()) / "CrystalOSD.cfg";
}

}

App::App(Options options) : m_options(std::move(options)) {}

int App::run() {
    if (!prepareHost()) return 1;
    std::optional<StartupAssets> loaded = loadStartupAssets(m_options);
    if (!loaded) return 1;
    m_assets = std::move(*loaded);
    if (!openWindow()) return 1;
    try {
        runSession();
    } catch (const render::DeviceLost& error) {
        core::log(core::Level::Error, core::Subsystem::Render, "device lost: {}", error.what());
        m_code = 2;
    } catch (const std::exception& error) {
        core::log(core::Level::Error, core::Subsystem::App, "fatal: {}", error.what());
        m_code = 1;
    }
    releaseSession();
    SDL_DestroyWindow(m_window);
    SDL_Quit();
    return m_code;
}

bool App::prepareHost() {
    try {
        m_storedAtStart = readStored(m_options.settings);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return false;
    }
    m_cards = cardPaths({m_options.pal, m_options.language, m_options.aspect, m_options.card1, m_options.card2}, m_storedAtStart);
    for (const auto& card : {m_cards.slot1, m_cards.slot2}) {
        std::error_code error;
        if (card && !std::filesystem::is_regular_file(*card, error)) {
            std::fprintf(stderr, "memory card: %s is not a file\n", card->string().c_str());
            return false;
        }
    }
    m_save = !m_options.isGolden() && !m_options.noSave && (m_options.soak == 0 || m_options.settingsGiven);
    try {
        m_hostZone = std::chrono::current_zone();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "host time zone: %s\n", error.what());
        return false;
    }
    return true;
}

bool App::openWindow() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return false;
    }
    m_window = SDL_CreateWindow("CrystalOSD", m_options.window ? m_options.window->first : 1280, m_options.window ? m_options.window->second : 896, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | (m_options.isGolden() ? SDL_WINDOW_HIDDEN : 0));
    if (!m_window) {
        std::fprintf(stderr, "window: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

void App::runSession() {
    const bool golden = m_options.isGolden();
    createRenderer();
    createColdAssets();
    if (!golden) initImGui();
    restorePanel();
    startAudio();
    openTrace();
    if (golden) {
        m_goldenStart = m_hostZone->to_sys(std::chrono::local_days{std::chrono::year(2026) / 1 / 1} + std::chrono::hours(12), std::chrono::choose::earliest);
        m_fixedNow = m_goldenStart;
        m_panel.mute = true;
    }
    startChain();
    if (!golden) produce();
    m_script = buildSoakScript(m_options, {m_reader, m_panel, m_window, m_screenshotName, m_adjustExpected});
    m_scriptNext = 0;
    m_begun = SDL_GetTicksNS();
    m_last = m_lastPresent = m_begun;
    if (golden) runGolden();
    else runLoop();
    report();
}

void App::createRenderer() {
    m_device = std::make_unique<render::Device>(m_window, render::DeviceOptions{m_options.validation, m_options.syncValidation});
    m_renderer = std::make_unique<render::NativeRenderer>(*m_device, m_options.shaders);
    const assets::AssetSet& decoded = *m_assets.decoded;
    if (m_assets.useTextureFiles) m_renderer->loadClockTextures(m_options.textures);
    else uploadClockTextures(*m_renderer, decoded);
    uploadOpeningTextures(*m_renderer, decoded);
    std::printf("opening textures: %s\n", m_assets.sourceOf(*decoded.find(assets::kOpeningTextures[0].name)).c_str());

    m_browserTextures = uploadBrowserTextures(*m_renderer, decoded);
    std::printf("browser textures: %s\n", m_browserTextures ? "decoded" : "missing: the Browser draws no chrome");
    if (const assets::Asset* container = decoded.find("ICOIMAGE")) {
        try {
            m_browserIcons = std::make_shared<const assets::IconImage>(assets::decodeIconImage(container->data));
        } catch (const std::exception& e) {
            std::printf("browser icons: %s\n", e.what());
        }
    }
    std::printf("browser icons: %s\n", m_browserIcons ? "decoded" : "missing: the Browser draws no 3D icons");
}

void App::createColdAssets() {
    // The clock starts as the console's does: the program's initial values, the init functions, the host's inputs (scene/ColdStart.cpp).
    m_renderer->setMesh(scene::MeshId::Rod, m_assets.meshAsset ? rodMeshOf(*m_assets.meshAsset) : scene::loadRodMesh(m_options.mesh));
    m_renderer->setMesh(scene::MeshId::Cube, m_assets.cubeAsset ? rodMeshOf(*m_assets.cubeAsset) : scene::loadRodMesh(m_options.cubeMesh));
    m_programData = scene::loadProgramData(scene::ProgramImage(std::move(m_assets.programFile)));
    if (!m_assets.fontFile.empty()) m_font = std::make_shared<const scene::Font>(std::move(m_assets.fontFile));
    else std::printf("no FNTOSD: the clock runs without text\n");
    m_coldAssets = scene::ColdAssets{std::shared_ptr<const scene::MenuData>(m_programData, &m_programData->menus), std::shared_ptr<const scene::cold::ColdData>(m_programData, &m_programData->cold), std::shared_ptr<const scene::TextData>(m_programData, &m_programData->text), m_font};
}

void App::loadVectorFont() {
    m_vectorLoaded = true;
    try {
        const auto begin = std::chrono::steady_clock::now();
        const assets::Bytes file = assets::readFile(vectorFontFile());
        const scene::VectorAtlas atlas = scene::buildVectorAtlas(file, *m_font);
        m_renderer->setVectorAtlas(atlas);
        std::printf("vector text: %s, %ux%u atlas, %.0f ms\n", vectorFontFile().string().c_str(), atlas.width, atlas.height, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    } catch (const std::exception& error) {
        core::log(core::Level::Warn, core::Subsystem::App, "vector text: {}; the console's glyphs are drawn", error.what());
        m_panel.vectorText = false;
    }
}

void App::initImGui() {
    m_swapchainFormat = m_device->swapchainFormat();
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplSDL3_InitForVulkan(m_window);
    ImGui_ImplVulkan_InitInfo imgui{};
    imgui.ApiVersion = VK_API_VERSION_1_4;
    imgui.Instance = m_device->instance();
    imgui.PhysicalDevice = m_device->physicalDevice();
    imgui.Device = m_device->device();
    imgui.QueueFamily = m_device->queueFamily();
    imgui.Queue = m_device->queue();
    imgui.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    imgui.MinImageCount = 2;
    imgui.ImageCount = std::max(3u, m_device->swapchainImageCount());
    imgui.UseDynamicRendering = true;
    imgui.PipelineInfoMain.PipelineRenderingCreateInfo = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    imgui.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    imgui.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &m_swapchainFormat;
    if (!ImGui_ImplVulkan_Init(&imgui)) throw std::runtime_error("ImGui Vulkan backend");
}

void App::restorePanel() {
    m_panelConfig = !m_options.isGolden() && !m_options.noSave && m_options.soak == 0 ? panelConfigPath() : std::filesystem::path{};
    if (!m_panelConfig.empty()) {
        try {
            restore(m_panel, readPanelConfig(m_panelConfig), m_device->sampleCounts());
        } catch (const std::exception& error) {
            core::log(core::Level::Warn, core::Subsystem::App, "{}; the panel starts from its defaults", error.what());
        }
    }
    if (m_options.mute) m_panel.mute = true;
    if (m_options.cleanSound) m_panel.cleanSound = *m_options.cleanSound;
    if (m_options.vectorText) m_panel.vectorText = *m_options.vectorText;
    if (m_options.graphics) m_panel.graphics = *m_options.graphics;
    m_info.deepColour = m_renderer->deepColourSupported();
    if (!m_info.deepColour) m_panel.graphics.deepColour = false;
    if (m_options.picture) m_panel.picture = *m_options.picture;
    if (m_options.resolution) m_panel.resolution = *m_options.resolution;
    m_savedPanel = lastingOf(m_panel);
    m_info.sampleCounts = m_device->sampleCounts();
}

void App::startAudio() {
    try {
        audio::LiveAudioOptions audioOptions;
        audioOptions.mute = m_options.mute;
        audioOptions.device = !m_options.isGolden();
        audioOptions.video = m_options.pal ? audio::Video::Pal : audio::Video::Ntsc;
        audioOptions.wav = m_options.audioWav;
        if (!m_options.audioWav.empty()) audioOptions.commandLog = m_options.audioWav.string() + ".commands.txt";
        const assets::AssetSet* decoded = m_assets.decoded.get();
        m_audio = std::make_unique<audio::LiveAudio>(decoded && decoded->find("SNDIMAGE") ? audio::clockSoundSources(*decoded) : audio::clockSoundSources(m_assets.folder), audioOptions);
        core::log(core::Level::Info, core::Subsystem::Audio, "init: ready, mute {}", m_options.mute);
    } catch (const std::exception& error) {
        core::log(core::Level::Error, core::Subsystem::Audio, "off: {}", error.what());
    }
}

void App::openTrace() {
    if (!m_options.traceFile.empty()) m_trace.open(m_options.traceFile, std::ios::trunc);
}

void App::releaseSession() {
    m_audio.reset();
    m_renderer.reset();
    m_device.reset();
}

scene::ConsoleSettings App::settings() const {
    if (m_clock && m_clock->externals().settings) return *m_clock->externals().settings;
    return m_coldSettings;
}

void App::setConsoleTo(const scene::DateWords& rtc) {
    m_offset = std::chrono::seconds(scene::unixOf(rtc) - utcSeconds(wallNow()) - int64_t(scene::kBaseZone) * 60);
}

}
