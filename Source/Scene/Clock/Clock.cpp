#include "Scene/Clock/Clock.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "Scene/Clock/Camera.hpp"
#include "Scene/DrawList.hpp"

namespace scene {

namespace {

void emitClockText(DrawList& out, const TextFrame& text) {
    for (const TextDraw& d : text.draws)
        if (d.kind == TextDraw::Kind::Glyph && d.layout != 0) throw std::runtime_error("text: the cache is laid out again after a glyph of this frame was drawn from it");
    emitText(out, text, "text");
}

}

Clock::Clock(const ClockInputs& in)
    : m_state(in.state), m_head(in.head), m_rods(in.rodTemplate), m_orbs(in.orbs), m_constants(in.constants), m_textRamps(in.text.ramps), m_passNames(in.passNames) {
    if (in.font && in.textData && in.menuData) m_text.emplace(in.font, in.textData, in.menuData, in.text);
    if (in.menus) {
        m_menus.emplace(in.menus->options);
        m_cubes.emplace();
        m_menusState = in.menus->menus;
        m_cubeState = in.menus->cubes;
        m_items = in.menus->items;
    }
}

void Clock::setWidth(int32_t width) {
    m_constants.width = width;
    m_head.state().fade.x1 = width << 4;
}

MenuWorld Clock::menuWorld() {
    return {m_state, m_head.state(), m_orbs.spriteFade, m_menusState, m_cubeState, m_items, m_constants.width, m_constants.height, &m_sounds, &m_rtcWrite};
}

// The clock screen's parts, in its order.
Frame Clock::frame(const FrameInputs& in) {
    Frame frame;
    frame.width = m_constants.width;
    frame.height = m_constants.height;
    frame.left = layoutLeft(m_constants.width);
    DrawList out(frame, m_passNames);

    m_state.time = in.time;
    if (!m_menus) m_state.timeFilled = in.timeFilled.value_or(1);
    m_state.scene.field = in.field;
    m_notes.clear();
    m_sounds.clear();
    m_rtcWrite.reset();
    MenuExternals ext;
    if (m_menus) {
        ext = in.menu;
        if (in.timeFilled) m_state.timeFilled = *in.timeFilled;
        if (in.configItems) {
            const bool modelsItem0 = m_menusState.configGate.has_value() && ext.settings.has_value();
            for (size_t i = modelsItem0 ? 1 : 0; i < m_items.size(); ++i) m_items[i] = (*in.configItems)[i];
        }
        if (in.threadStep) {
            MenuWorld world = menuWorld();
            Menus::between(world, ext, m_notes);
        }
    }
    const CameraMatrices camera = Camera::matrices(m_state);

    const int32_t item0 = m_menus ? m_items[0] : in.item0;

    out.clear("clear", TargetName::Display, in.displayIndex == 0 ? m_constants.firstDisplayClear : m_constants.clearColour, m_constants.width, m_constants.height);
    m_head.head(out, m_state, m_constants, camera.view, camera.screen);

    const std::vector<DepthNode> rodList = m_rods.place(m_state, camera.view);
    const std::array<OrbPlacement, kOrbCount> placed = Orbs::step(m_orbs, m_state, m_constants, camera.view, camera.screen);
    m_rods.rodTemplate().local = placed[kOrbCount - 1].local;

    // The rods, then the orbs 0 to 6, by the depth of their origin.
    std::vector<DepthNode> list = rodList;
    for (int k = 0; k < kOrbCount; ++k) insertByDepth(list, {true, k, placed[static_cast<size_t>(k)].depthKey});
    for (const DepthNode& node : list) {
        if (node.orb) {
            Orbs::draw(out, m_orbs, m_constants, node.index, placed[static_cast<size_t>(node.index)]);
            continue;
        }
        m_rods.draw(out, m_state, m_constants, node.index, camera.view, camera.screen);
    }
    for (int32_t pass = 0; pass < 2; ++pass) m_rods.drawExtra(out, m_state, m_constants, pass, camera.view, camera.screen);

    m_head.state().vignetteRamp = m_state.vignetteRamp;
    m_head.overlay(out, m_state, m_constants);
    m_state.vignetteRamp = m_head.state().vignetteRamp;
    m_head.tripsAfter(out, m_state, m_constants);

    ClockState atMenus;
    ConfigItems atItems{};
    TextRamps pageRamps;
    std::optional<PagesInputs> pages;
    if (m_menus) {
        m_cubes->draw(out, m_cubeState, m_head.state(), m_state, {m_constants.width, m_constants.height, in.field, m_menusState.body});
        MenuWorld world = menuWorld();
        Menus::menuStep(world, ext);
        atMenus = m_state;
        atItems = m_items;
        MenusState before = m_menusState;
        {
            // The pages' function runs before the page's input: its list crossfade is the step's without a move.
            ClockState probeClock = m_state;
            HeadState probeHead = m_head.state();
            Ramp probeFade = m_orbs.spriteFade;
            MenusState probeMenus = m_menusState;
            CubeState probeCubes = m_cubeState;
            ConfigItems probeItems = m_items;
            MenuWorld probe{probeClock, probeHead, probeFade, probeMenus, probeCubes, probeItems, m_constants.width, m_constants.height};
            MenuExternals masked = ext;
            masked.pad.pressed &= ~(pad::Up | pad::Down);
            std::vector<std::string> sink;
            m_menus->step(probe, masked, sink);
            before.listFade = probeMenus.listFade;
        }
        const ConfigEntry& chosen = m_menusState.entries.at(static_cast<size_t>(std::clamp(m_menusState.page.selected, 0, 8)));
        if ((ext.pad.pressed & pad::Cross) && m_menusState.page.ramp.state == 2 && m_menusState.page.level == 0 &&
            std::find(m_unmodelled.begin(), m_unmodelled.end(), chosen.stringCallback) != m_unmodelled.end()) {
            ext.pad.pressed &= ~pad::Cross;
            m_notes.push_back("an entry whose value is not modelled cannot be entered");
        }
        m_menus->step(world, ext, m_notes);
        if (m_text && ext.settings && in.menu.settings && *ext.settings != *in.menu.settings)
            m_text->settingsSaved(*ext.settings);
        const TextRamps& constants = in.textRamps ? *in.textRamps : m_textRamps;
        pageRamps = textRampsOf(menusAtPages(before, m_menusState), constants);
        pages = pagesOf(menusAtPages(before, m_menusState), atMenus, atItems, pageRamps, kLayoutWidth, m_constants.height);
        out.cut();
        if (m_text) {
            PagesFrame drawn = m_text->pages(*pages);
            emitClockText(out, drawn.text);
            m_unmodelled = std::move(drawn.unmodelled);
            if (drawn.titleWidth) m_menusState.page.titleWidth = *drawn.titleWidth;
            out.cut();
        }
    }
    m_head.bars(out, m_state, m_constants, item0);
    out.cut();
    if (m_text) {
        TextFrameInputs text;
        text.items = in.items;
        text.item0 = in.item0;
        text.overlayLevel = m_state.overlayLevel;
        text.tail = m_state.tail;
        text.menu = m_state.menuRamp;
        text.width = kLayoutWidth;
        text.height = m_constants.height;
        if (m_menus) {
            text.items = {m_items[6], m_items[7], m_items[8], m_items[9], m_items[10], m_items[11]};
            text.item0 = m_items[0];
            text.overlayLevel = atMenus.overlayLevel;
            text.tail = atMenus.tail;
            text.menu = atMenus.menuRamp;
            text.ramps = textRampsOf(m_menusState, in.textRamps ? *in.textRamps : m_textRamps);
        }
        TextFrame drawn = m_text->frame(text);
        emitClockText(out, drawn);
        frame.glyphs = std::move(drawn.glyphs);
        out.cut();
    }
    m_head.column(out, m_constants);

    ClockLogic::step(m_state);
    if (m_menus) {
        MenuWorld world = menuWorld();
        Menus::endOfFrame(world, ext);
        m_external = ext;
    }
    return frame;
}


}
