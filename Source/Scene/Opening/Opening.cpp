#include "Scene/Opening/Opening.hpp"

#include "Scene/Cold/ColdState.hpp"

#include <stdexcept>

namespace scene::opening {

namespace {

constexpr float kNearEnough = 73.0f;
constexpr uint32_t kElfRandSeed = 1;
constexpr uint32_t kGhostRandCalls = 385;
constexpr uint32_t kSetUpRandCalls = kGhostRandCalls + 1;
constexpr uint32_t kPhaseModulus = 0x929;
constexpr uint32_t kPhaseBase = 0xD80;
constexpr uint32_t kRandCallsPerQuad = 4;

uint32_t drawnPhase() {
    const uint32_t state = advanceRand(advanceRand(kElfRandSeed, kGhostRandCalls), 1);
    return (state & 0x7FFFFFFFu) % kPhaseModulus + kPhaseBase;  // InitLightsCubes 0x220CB0
}

TowerMatrices towerMatrices(const Matrices& m) {
    Mat4 identity{};
    for (size_t i = 0; i < 4; ++i) identity[i][i] = 1.0f;
    return {identity, m.worldToScreen, m.normalLight};
}

}

Opening::Opening(const BootOptions& options, const OpeningData& data)
    : m_options(options),
      m_timeline(options, Timeline::initialState(1)),
      m_towers(options.history.value_or(History{}), data.towers),
      m_lights(drawnPhase()),
      m_cubes(data.cubes) {
    m_randCalls = kSetUpRandCalls;
    m_step = m_timeline.step(options.disc.first);
    m_timeline.sceneSetUp();
    m_camera = m_timeline.state().camera;
    if (!options.coldStart) m_step.matrices = Matrices{};
}

uint32_t Opening::randState() const {
    return advanceRand(kElfRandSeed, m_randCalls);
}

void Opening::advance() {
    m_counter = m_timeline.state().counter;
    m_step = m_timeline.step(m_options.disc.later);
    m_camera = m_timeline.state().camera;
    if (m_step.result == 0) return;
    m_ended = true;
    HandOffInputs in;
    in.snapshot = static_cast<uint32_t>(m_timeline.state().snapshot);
    in.clockForced = m_options.clockForced;
    in.hddReady = m_options.hddReady;
    in.hddExec = m_options.hddExec;
    m_handOff = decide(in);
}

// opening_thread_set_vars_2 0x0021AE78 (jal 0x0021ABF0, before OpeningInit): module 4 queues 0x6150 then 0x6140 on the ring temporaries;
// module 1 queues 0x6140, 0 with the registers it was entered with (measured 0 and 0).
std::vector<SoundCommand> Opening::startCommands() const {
    if (m_options.module == 4) return {{0x6150, 2, 0, 0}, {0x6140, 6, 0, 0, true, true}};
    if (m_options.module == 1) return {{0x6140, 0, 0, 0}};
    return {};
}

Frame Opening::frame() {
    if (m_ended) throw std::logic_error("the opening has ended");
    Frame out;
    out.textureSet = TextureSet::Opening;
    out.depthBits = 24;
    out.width = m_width;
    out.left = layoutLeft(m_width);
    const Screen screen{m_width, out.height};

    const Matrices& m = m_step.matrices;
    const int32_t counter = m_counter;
    FlatInputs flat;
    flat.counter = counter;
    flat.width = m_width;
    flat.logoAlpha = m_step.logoAlpha;
    flat.fadeAlpha = m_step.fadeAlpha;
    flat.blurLevel = m_step.blurLevel;
    flat.fillSprites = counter < 2 && m_options.coldStart ? 1 : 2;

    DrawList list(out, true);
    Flat::scissor(flat, list);
    m_towers.draw(counter, towerMatrices(m), m_camera, list, screen);
    Flat::ghost(flat, list);
    Flat::copyToStore(flat, list);
    m_fog.draw(m.worldToScreen, list, screen);
    if (m_camera[2] < kNearEnough) {
        m_lights.draw(counter, m.worldToScreen, list, screen);
        m_randCalls += kRandCallsPerQuad * static_cast<uint32_t>(m_lights.stats().quadsDrawn);
        m_cubes.draw(m, m_camera, list, counter & 1, screen);
    }
    if (m_step.blurLevel > 0) Flat::blur(flat, list);
    if (m_step.fadeAlpha >= 0) Flat::fade(flat, list);
    if (m_step.logoAlpha >= 0) Flat::logo(flat, list);
    Flat::bars(flat, list);

    m_sounds = m_step.sounds;
    m_commands.clear();
    // Stage 2 handler 0x0021F0F8: a 0x6140 carries a2 = low 16 bits of D_003DB800 (0x0021EF44) and a3 as entered (measured 0x8000).
    for (const SoundEvent& e : m_sounds) {
        if (e.id == 0x6140) m_commands.push_back({0x6140, static_cast<uint16_t>(e.argument), 0xB800, 0x8000});
        else if (e.id == 0x6150) m_commands.push_back({0x6150, 0, 0, static_cast<uint16_t>(e.argument)});
    }
    advance();
    return out;
}


}
