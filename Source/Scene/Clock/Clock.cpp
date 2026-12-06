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

// The state of each send. The far faces
// sample the frame (gs.frameTexture) into the work buffer, the near ones the work buffer into the refraction buffer;
// the grain sends add with an offset and subtract without; the layer's reflection is clock texture 5.
DrawState cubeHeader(CubeSend send, bool edge, int32_t width, int32_t height) {
    const BlendOp bent = edge ? BlendOp::AlphaOver : BlendOp::Opaque;
    const Material grain = fromTexture(2, CoordinateKind::Projective, Sampling::Repeat);
    switch (send) {
    case CubeSend::RefractedFar:
        return {"cube refracted far", TargetName::Work, PassTopology::Triangles, withState(fromTarget(TargetName::Display, true, width, height), bent, DepthTest::Always), edge, true};
    case CubeSend::GrainOffsetFar:
        return {"cube grain offset far", TargetName::Work, PassTopology::Triangles, withState(grain, BlendOp::Add, DepthTest::GreaterEqual), false, true};
    case CubeSend::GrainPlainFar:
        return {"cube grain plain far", TargetName::Work, PassTopology::Triangles, withState(grain, BlendOp::Subtract, DepthTest::GreaterEqual), false, true};
    case CubeSend::EdgeColour:
        return {"cube edge colour", TargetName::RefractionSource, PassTopology::Triangles, withState(Material{}, BlendOp::AlphaOver, DepthTest::Always), true, true, true};
    case CubeSend::Depth:
        return {"cube depth", TargetName::RefractionSource, PassTopology::Triangles, withState(Material{}, BlendOp::Add, DepthTest::GreaterEqual), true, true, true};
    case CubeSend::RefractedNear:
        return {"cube refracted near", TargetName::RefractionSource, PassTopology::Triangles, withState(fromTarget(TargetName::Work, false, width, height), bent, DepthTest::Always), edge,
                true};
    case CubeSend::GrainOffsetNear:
        return {"cube grain offset near", TargetName::RefractionSource, PassTopology::Triangles, withState(grain, BlendOp::Add, DepthTest::GreaterEqual), false, true};
    case CubeSend::GrainPlainNear:
        return {"cube grain plain near", TargetName::RefractionSource, PassTopology::Triangles, withState(grain, BlendOp::Subtract, DepthTest::GreaterEqual), false, true};
    case CubeSend::LayerReflection:
        return {"cube layer reflection", TargetName::Work, PassTopology::Triangles, withState(fromTexture(5, CoordinateKind::Texel, Sampling::Clamp), bent, DepthTest::Always), edge, true};
    case CubeSend::LayerAlpha:
        return {"cube layer alpha", TargetName::Work, PassTopology::Triangles, withState(Material{}, BlendOp::Add, DepthTest::GreaterEqual), edge, true, true};
    case CubeSend::LayerClear:
    case CubeSend::HalfBuffer:
    case CubeSend::Added:
    case CubeSend::ChainShrink:
    case CubeSend::ChainStretch:
    case CubeSend::ToDisplay:
        break;
    }
    throw std::runtime_error("a cube send that is not a face send");
}

void emitCubes(DrawList& out, const std::vector<CubeDraw>& draws, int32_t width, int32_t height) {
    for (const CubeDraw& d : draws) {
        if (d.send == CubeSend::LayerClear) {
            out.clear(out.names() ? "cubes layer clear" : "", TargetName::Work, d.clear, width, height);
        } else if (d.rectangle) {
            drawRect(out, *d.rectangle, width, height);
        } else {
            for (const RodFaceDraw& face : d.faces) {
                out.state(cubeHeader(d.send, face.edgeSmoothing, width, height));
                out.strip(face.strip);
            }
        }
    }
}

// The text's draws, all to the display with its field half line. A glyph is a Gouraud, textured,
// blended fan (PRIM 0x5D) of the glyph cache, ST, region clamp to its cell, bilinear (TEX1 0x60), blend 0x44, depth
// test always (Font_PutsPackets' TEST 0x30000); the hint's picture is DrawIcon's rectangle (func_00233770) of a clock
// texture bound with blend 0x44 and depth test always (func_002349E0).
void emitText(DrawList& out, const TextFrame& text) {
    for (const TextDraw& d : text.draws) {
        if (d.kind == TextDraw::Kind::Glyph) {
            if (d.layout != 0) throw std::runtime_error("text: the cache is laid out again after a glyph of this frame was drawn from it");
            Material m = fromTexture(kGlyphTexture, CoordinateKind::Projective, Sampling::ClampToRegion);
            m.region = d.glyph.region;
            m.blend = BlendOp::AlphaOver;
            m.gouraud = true;
            out.state({"text", TargetName::Display, PassTopology::Triangles, m, false, true});
            std::vector<Vertex>& fan = out.scratch();
            for (const GlyphVertex& g : d.glyph.fan) fan.push_back({g.x, g.y, 0, g.s, g.t, g.q, g.colour[0], g.colour[1], g.colour[2], g.colour[3]});
            out.fan(fan);
            continue;
        }
        const Rect& r = d.icon;
        out.state({"hint picture", TargetName::Display, PassTopology::Sprites, withState(fromTexture(d.texture, CoordinateKind::Texel, Sampling::Clamp), BlendOp::AlphaOver, DepthTest::Always),
                 false, true});
        const auto corner = [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            return Vertex{float(x) / 16.0f, float(y) / 16.0f, static_cast<uint32_t>(r.z) & 0xffffff, float(u & 0xffff) / 16.0f, float(v & 0xffff) / 16.0f, 1,
                          static_cast<uint8_t>(r.colour[0]), static_cast<uint8_t>(r.colour[1]), static_cast<uint8_t>(r.colour[2]), static_cast<uint8_t>(r.colour[3])};
        };
        out.sprite(corner(r.x0, r.y0, r.u0, r.v0), corner(r.x1, r.y1, r.u1, r.v1));
    }
}

}

Clock::Clock(const ClockInputs& in)
    : m_state(in.state), m_head(in.head), m_rods(in.mesh, in.rodTemplate), m_orbs(in.orbs), m_clearColour(in.clearColour), m_firstDisplayClear(in.firstDisplayClear), m_tube(in.tube),
      m_minuteFactor(in.minuteFactor), m_fractionEasing(in.fractionEasing), m_orbColour(in.orbColour), m_hasEntryData(in.hasEntryData), m_wide(in.wide), m_orbRandom(in.orbRandom), m_orbColours(in.orbColours), m_width(in.width), m_height(in.height), m_textRamps(in.text.ramps), m_passNames(in.passNames) {
    if (in.font && in.program) m_text.emplace(in.font, in.program, in.text);
    if (in.menus) {
        m_menus.emplace(in.menus->options);
        m_cubes.emplace(in.menus->cubeMesh);
        m_menusState = in.menus->menus;
        m_cubeState = in.menus->cubes;
        m_items = in.menus->items;
    }
}

MenuWorld Clock::menuWorld() {
    return {m_state, m_head.state(), m_orbs.spriteFade, m_menusState, m_cubeState, m_items, m_width, m_height, &m_sounds, &m_rtcWrite};
}

// The clock screen's parts, in its order.
Frame Clock::frame(const FrameInputs& in) {
    Frame frame;
    frame.width = m_width;
    frame.height = m_height;
    frame.field = in.field;
    frame.displayIndex = in.displayIndex;
    DrawList out(frame, m_passNames);

    m_state.time = in.time;
    if (!m_menus) m_state.timeFilled = in.timeFilled.value_or(1);
    m_state.scene.field = in.field;
    m_strings.clear();
    m_notes.clear();
    m_sounds.clear();
    m_rtcWrite.reset();
    MenuExternals ext;
    if (m_menus) {
        ext = in.menu;
        if (in.timeFilled) m_state.timeFilled = *in.timeFilled;
        if (in.configItems) {
            const bool modelsItem0 = m_menusState.configGate.has_value() && ext.mechaconParam.has_value();
            for (size_t i = modelsItem0 ? 1 : 0; i < m_items.size(); ++i) m_items[i] = (*in.configItems)[i];
        }
        if (in.threadStep) {
            MenuWorld world = menuWorld();
            Menus::between(world, ext, m_notes);
        }
    }
    const CameraMatrices camera = Camera::matrices(m_state);

    HeadInputs head;
    head.width = m_width;
    head.height = m_height;
    head.mode = m_state.mode;
    head.overlayLevel = m_state.overlayLevel;
    head.level = static_cast<uint32_t>(m_state.level);
    head.counter = m_state.counter;
    head.item0 = m_menus ? m_items[0] : in.item0;
    head.proportionX = m_state.proportions.ax;
    head.proportionY = m_state.proportions.ay;
    head.clearColour = m_clearColour;
    head.tube = m_tube;

    out.clear("clear", TargetName::Display, in.displayIndex == 0 ? m_firstDisplayClear : m_clearColour, m_width, m_height);
    m_head.head(out, head, camera.view, camera.screen);

    RodsInput rods;
    rods.currentRod = m_state.state.currentRod;
    rods.secondsAngle = m_state.state.secondsAngle;
    rods.rodAngle = m_state.state.rodAngle;
    for (size_t i = 0; i < 12; ++i) {
        const RodState& r = m_state.state.rods[i];
        rods.rods[i] = {r.appearance, r.progress, r.base, r.reflection};
    }
    rods.accent = m_state.state.accent;
    rods.fourth = m_state.state.fourth;
    rods.width = m_width;
    rods.height = m_height;
    rods.field = in.field;
    const std::vector<DepthNode> rodList = m_rods.place(rods, camera.view);

    OrbInputs orbs;
    orbs.milliseconds = m_state.time.milliseconds;
    orbs.seconds = m_state.time.seconds;
    orbs.minutes = m_state.time.minutes;
    orbs.secondHand = m_state.eased.secondHand;
    orbs.hourHand = m_state.eased.hourHand;
    orbs.progress = m_state.eased.progress;
    orbs.minuteFactor = m_minuteFactor;
    orbs.fractionEasing = m_fractionEasing;
    orbs.sceneScale = m_state.scene.scale;
    orbs.colour = m_orbColour;
    orbs.mode = m_state.mode;
    orbs.overlayLevel = m_state.overlayLevel;
    orbs.hasEntryData = m_hasEntryData;
    orbs.wide = m_wide;
    orbs.random = m_orbRandom;
    for (size_t k = 0; k < kOrbCount; ++k) orbs.colours[k] = m_orbColours[k];
    orbs.width = m_width;
    orbs.height = m_height;
    m_orbs.fraction = m_state.eased.fraction;
    const std::array<OrbPlacement, kOrbCount> placed = Orbs::step(m_orbs, orbs, camera.view, camera.screen);
    m_state.eased.fraction = m_orbs.fraction;
    m_rods.rodTemplate().local = placed[kOrbCount - 1].local;

    // The rods, then the orbs 0 to 6, by the depth of their origin.
    std::vector<DepthNode> list = rodList;
    for (int k = 0; k < kOrbCount; ++k) insertByDepth(list, {true, k, placed[static_cast<size_t>(k)].depthKey});
    for (const DepthNode& node : list) {
        if (node.orb) {
            Orbs::draw(out, m_orbs, orbs, node.index, placed[static_cast<size_t>(node.index)]);
            continue;
        }
        m_rods.draw(out, node.index, camera.view, camera.screen);
    }
    for (int32_t pass = 0; pass < 2; ++pass) m_rods.drawExtra(out, pass);

    m_head.state().vignetteRamp = m_state.vignetteRamp;
    m_head.overlay(out, head);
    m_state.vignetteRamp = m_head.state().vignetteRamp;
    m_head.tripsAfter(out, head);

    ClockState atMenus;
    ConfigItems atItems{};
    TextRamps pageRamps;
    std::optional<PagesInputs> pages;
    if (m_menus) {
        emitCubes(out, m_cubes->frame(m_cubeState, m_head.state(), m_state, {m_width, m_height, in.field, m_menusState.body}), m_width, m_height);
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
            MenuWorld probe{probeClock, probeHead, probeFade, probeMenus, probeCubes, probeItems, m_width, m_height};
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
        if (m_text && ext.mechaconParam && in.menu.mechaconParam && *ext.mechaconParam != *in.menu.mechaconParam)
            m_text->settingsSaved(ext.mechaconParam->at(0), ext.mechaconParam->at(1));
        const TextRamps& constants = in.textRamps ? *in.textRamps : m_textRamps;
        pageRamps = textRampsOf(menusAtPages(before, m_menusState), constants);
        pages = pagesOf(menusAtPages(before, m_menusState), atMenus, atItems, pageRamps, m_width, m_height);
        out.cut();
        if (m_text) {
            PagesFrame drawn = m_text->pages(*pages);
            emitText(out, drawn.text);
            m_strings = std::move(drawn.text.strings);
            m_unmodelled = std::move(drawn.unmodelled);
            if (drawn.titleWidth) m_menusState.page.titleWidth = *drawn.titleWidth;
            out.cut();
        }
    }
    m_head.bars(out, head);
    frame.textAt = frame.passes.size();
    out.cut();
    if (m_text) {
        TextFrameInputs text;
        text.items = in.items;
        text.item0 = in.item0;
        text.overlayLevel = m_state.overlayLevel;
        text.tail = m_state.tail;
        text.menu = m_state.menuRamp;
        text.width = m_width;
        text.height = m_height;
        if (m_menus) {
            text.items = {m_items[6], m_items[7], m_items[8], m_items[9], m_items[10], m_items[11]};
            text.item0 = m_items[0];
            text.overlayLevel = atMenus.overlayLevel;
            text.tail = atMenus.tail;
            text.menu = atMenus.menuRamp;
            text.ramps = textRampsOf(m_menusState, in.textRamps ? *in.textRamps : m_textRamps);
        }
        TextFrame drawn = m_text->frame(text);
        emitText(out, drawn);
        frame.glyphs = std::move(drawn.glyphs);
        m_strings.insert(m_strings.end(), std::make_move_iterator(drawn.strings.begin()), std::make_move_iterator(drawn.strings.end()));
        out.cut();
    }
    m_head.column(out, head);

    ClockLogic::step(m_state);
    if (m_menus) {
        MenuWorld world = menuWorld();
        Menus::endOfFrame(world, ext);
        m_external = ext;
    }
    return frame;
}


}
