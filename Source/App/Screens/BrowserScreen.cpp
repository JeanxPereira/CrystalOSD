#include "App/Screens/BrowserScreen.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "App/Screens/BrowserSaves.hpp"
#include "Assets/MemoryCard.hpp"
#include "Scene/opening/Flat.hpp"

namespace app {

namespace {

scene::browser::DeviceSlot readCard(const std::optional<std::filesystem::path>& path) {
    scene::browser::DeviceSlot slot;
    if (!path) return slot;
    std::string error;
    const std::optional<assets::MemoryCard> card = assets::MemoryCard::open(*path, &error);
    if (!card) {
        std::fprintf(stderr, "memory card: %s: %s\n", path->string().c_str(), error.c_str());
        return slot;
    }
    const assets::CardInfo& info = card->info();
    if (info.state == assets::CardInfo::Unformatted) {
        slot.state = scene::browser::CardState::Unformatted;
    } else if (info.state == assets::CardInfo::Formatted) {
        slot.state = scene::browser::CardState::Formatted;
        slot.kb = info.displayKb;
        const scene::browser::SaveList list = scene::browser::listSaves(cardDirectory(*card), 0, 0);
        slot.hasSaves = list.listCount > 0;
        slot.listCount = list.listCount;
        slot.saves = scene::browser::makeRecords(list, 0, cardFiles(*card));
    }
    return slot;
}

scene::browser::DeviceSlots readCards(const CardPaths& cards) {
    scene::browser::DeviceSlots slots;
    slots[0] = readCard(cards.slot1);
    slots[4] = readCard(cards.slot2);
    return slots;
}

scene::browser::Slots presentOf(const scene::browser::DeviceSlots& slots) {
    scene::browser::Slots out;
    for (size_t i = 0; i < slots.size(); ++i) out.present[i] = slots[i].state != scene::browser::CardState::None;
    return out;
}

std::string titleOf(const scene::Text<scene::NativeArithmetic>& text, const std::vector<int32_t>& ids) {
    std::string out;
    for (const int32_t id : ids) out += text.osdString(id);
    return out;
}

}

BrowserScreen::BrowserScreen(bool pal, const CardPaths& cards, const BrowserText& text)
    : m_pal(pal), m_cards(cards), m_slots(readCards(cards)), m_shell(presentOf(m_slots), pal), m_devices(m_slots, pal) {
    if (text.font && text.program) {
        m_text.emplace(text.font, text.program, text.inputs);
        m_chrome.emplace(text.program, *m_text);
    }
}

void BrowserScreen::step() {
    const int32_t fadeCounter = m_shell.fade().count;
    scene::browser::ShellInput input;
    input.padEdge = m_pad.pressed;
    input.padHeld = m_pad.held;
    input.pal = m_pal;
    input.rootCircleReady = m_rootCircleReady && m_devices.rootCircleReady();
    ++m_steps;
    scene::browser::DevicesInput row;
    row.pad = m_pad;
    row.pal = m_pal;
    row.inputOpen = m_shell.inputOpen(input);
    scene::browser::DevicesOutput rowOutput = m_devices.step(row);
    scene::browser::ShellOutput output = m_shell.step(input);
    m_sounds.clear();
    m_spdif = false;
    for (const scene::SoundCommand& sound : output.sounds) {
        if (sound.id == scene::browser::kSpdifRemoteId) m_spdif = true;
        else m_sounds.push_back(sound);
    }
    m_sounds.insert(m_sounds.end(), rowOutput.sounds.begin(), rowOutput.sounds.end());
    if (output.leave) {
        m_leave = true;
        m_previousModule = output.previousModule;
    }
    compose(fadeCounter, output.fadeAlpha);
}

void BrowserScreen::compose(int fadeCounter, int fadeAlpha) {
    if (m_chrome) {
        scene::browser::ChromeState state;
        state.displayIndex = m_display;
        state.pal = m_pal;
        state.fadeCounter = fadeCounter;
        state.fadeAlpha = fadeAlpha;
        state.pageFade = m_devices.pageIn();
        state.leftTitle = titleOf(*m_text, m_devices.leftTitleIds());
        state.rightTitle = titleOf(*m_text, m_devices.rightTitleIds());
        state.dialogCount = m_shell.dialog().count();
        state.dialogKind = m_shell.dialog().kind();
        const int32_t counter = std::min<int32_t>(m_steps, 24);
        state.guide.push_back({1, counter, "Back"});
        if (!m_shell.dialog().active() && m_devices.onRoot()) state.guide.push_back({3, counter, m_text->osdString(0x1B5)});
        m_frame = m_chrome->frame(state, [this](scene::Frame& frame) { m_devices.drawIcons(frame, m_iconDrawer); });
        m_devices.drawText(*m_text, m_frame, state.width);
    } else {
        m_frame = {};
        m_frame.depthBits = 24;
        m_frame.textureSet = scene::TextureSet::Opening;
        scene::opening::Flat<scene::NativeArithmetic>::scissor(m_frame.passes);
        scene::opening::FlatInputs fade;
        fade.fadeAlpha = fadeAlpha;
        if (fadeAlpha >= 0) scene::opening::Flat<scene::NativeArithmetic>::fade(fade, m_frame.passes);
    }
    m_frame.displayIndex = m_display;
    m_display ^= 1;
}

}
