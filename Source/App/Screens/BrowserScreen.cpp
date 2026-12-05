#include "App/Screens/BrowserScreen.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "App/Screens/BrowserSaves.hpp"
#include "Assets/MemoryCard.hpp"
#include "Scene/opening/Flat.hpp"

namespace app {

namespace {

constexpr int32_t kGuideLabelBase = 0x54;
constexpr int32_t kGuideOptionsLabel = 0x1B5;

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
        m_detailConstants = scene::browser::DetailConstants::load(*text.program);
        const scene::TextSettings& settings = text.inputs.settings;
        m_devices.setDetailSettings({settings.settingsWord, static_cast<uint32_t>(settings.dateFormat), pal});
        if (text.icons) m_icons.emplace(text.program, text.icons, pal);
        scene::browser::IconCamera camera;
        camera.pal = pal;
        m_devices.setFlare(scene::browser::FlareConstants::load(*text.program), scene::browser::IconDraw<scene::NativeArithmetic>::viewProjection(camera));
    }
}

const assets::MemoryCard* BrowserScreen::cardImage(int32_t slot) {
    const size_t index = static_cast<size_t>(slot);
    if (index >= m_cardImages.size()) return nullptr;
    if (!m_cardTried[index]) {
        m_cardTried[index] = true;
        const std::optional<std::filesystem::path>& path = slot == 0 ? m_cards.slot1 : slot == 4 ? m_cards.slot2 : std::optional<std::filesystem::path>{};
        if (path) m_cardImages[index] = assets::MemoryCard::open(*path);
    }
    return m_cardImages[index] ? &*m_cardImages[index] : nullptr;
}

// HDD OSD 0x2599C8: the flare is sent after the cursor's mesh, before the meshes or after them (Devices::flareSlot).
void BrowserScreen::drawIcons(scene::Frame& frame) {
    using scene::browser::FlareSlot;
    if (m_icons) {
        m_icons->beginFrame();
        m_icons->setPage(m_devices.pageMatrix());
    }
    const FlareSlot slot = m_devices.flareSlot();
    const int32_t cursor = m_devices.flareItem();
    const int32_t device = m_devices.pageDevice();
    if (m_devices.onRoot()) {
        if (slot == FlareSlot::BeforeItems) m_devices.drawFlare(frame);
        for (const scene::browser::DeviceIcon& icon : m_devices.icons()) {
            if (m_icons) m_icons->drawDevice(frame, icon, m_devices.layout(), device);
            if (slot == FlareSlot::AfterCursor && icon.index == cursor) m_devices.drawFlare(frame);
        }
        if (slot == FlareSlot::AfterItems) m_devices.drawFlare(frame);
        return;
    }
    const int32_t card = device - scene::browser::kDeviceFirstCard;
    const scene::browser::PageLayout layout = m_devices.saveLayout();
    if (m_icons)
        for (const scene::browser::DeviceIcon& icon : m_devices.icons()) m_icons->drawDevice(frame, icon, layout, device);
    if (slot == FlareSlot::BeforeItems) m_devices.drawFlare(frame);
    const assets::MemoryCard* image = m_icons ? cardImage(card) : nullptr;
    const SaveIconReader reader = image ? cardFiles(*image) : SaveIconReader{};
    for (const scene::browser::SaveItem& item : m_devices.saveItems()) {
        if (image) m_icons->drawSave(frame, item, layout, card, reader);
        if (slot == FlareSlot::AfterCursor && item.index == cursor) m_devices.drawFlare(frame);
    }
    if (slot == FlareSlot::AfterItems) m_devices.drawFlare(frame);
}

void BrowserScreen::step() {
    const int32_t fadeCounter = m_shell.fade().count;
    scene::browser::ShellInput input;
    input.padEdge = m_pad.pressed;
    input.padHeld = m_pad.held;
    input.pal = m_pal;
    input.rootCircleReady = m_rootCircleReady && m_devices.rootCircleReady();
    scene::browser::DevicesInput row;
    row.pad = m_pad;
    row.pal = m_pal;
    row.inputOpen = m_shell.inputOpen(input);
    row.dialogActive = m_shell.dialog().active();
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

void BrowserScreen::drawDetail(scene::Frame& frame, const scene::browser::ChromeState& state) {
    const scene::browser::DetailFlow& detail = m_devices.detail();
    if (!detail.active() || !detail.page() || !m_detailConstants) return;
    scene::browser::DetailView view;
    view.count = detail.count();
    view.pal = m_pal;
    view.shade = detail.shade();
    view.state = detail.state();
    view.selected = detail.selection();
    view.name = titleOf(*m_text, scene::browser::titleIds(m_devices.pageDevice()));
    const scene::browser::DetailText text = m_chrome->detail(frame, state, *detail.page(), view, *m_detailConstants);
    if (text.options) m_devices.advanceDetailTimers();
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
        state.saveTitle = m_devices.saveTitle();
        state.dialogCount = m_shell.dialog().count();
        state.dialogKind = m_shell.dialog().kind();
        const scene::browser::GuideRamp& guide = m_devices.guide();
        for (const int32_t slot : {scene::browser::kGuideBack, scene::browser::kGuideEnter}) {
            const int32_t picture = state.videoSwap ? scene::browser::kGuideBack + scene::browser::kGuideEnter - slot : slot;
            state.guide.push_back({slot, guide.counter(slot), m_text->osdString(kGuideLabelBase + picture)});
        }
        state.guide.push_back({scene::browser::kGuideOptions, guide.counter(scene::browser::kGuideOptions), m_text->osdString(kGuideOptionsLabel)});
        m_frame = m_chrome->frame(state, [this, &state](scene::Frame& frame) {
            drawIcons(frame);
            m_devices.drawIcons(frame, m_iconDrawer);
            drawDetail(frame, state);
        });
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
