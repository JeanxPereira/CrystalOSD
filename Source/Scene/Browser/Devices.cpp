#include "Scene/Browser/Devices.hpp"

#include <algorithm>
#include <optional>

#include "Scene/Browser/Chrome.hpp"

namespace scene::browser {

namespace {

constexpr float kSelectionStep = 0.013f;
constexpr float kPhaseWrap = 1048576.0f;
constexpr int32_t kEmptyFadeMax = 60;
constexpr int32_t kStatusAlphaOpen = 10;
constexpr int32_t kStatusAlphaSpan = 0x1a - 10;
constexpr int32_t kFloor = 0;
constexpr int32_t kControlGrid = 0;
constexpr int32_t kControlFocus = 2;
constexpr int32_t kWindowRecords = 20;
constexpr int32_t kWindowLast = kWindowRecords - 1;
constexpr int32_t kWindowRows = 15;
constexpr int32_t kSlide = 16, kSlidePal = 14;
constexpr int32_t kAppear = 16, kAppearPal = 14;
constexpr int32_t kKindNoTitle = 0x13, kKindLine = 0x11;
constexpr int32_t kFlagTitled = 4;
constexpr size_t kTitleBytes = 48;
constexpr uint32_t kHeldStops = browserpad::Up | browserpad::Down | browserpad::Left | browserpad::Right | browserpad::Circle;

constexpr float kHeaderX = 80.0f;
constexpr int32_t kHeaderNameY = 31;
constexpr int32_t kHeaderFreeY = 43;
constexpr float kHeaderNameRatio = 0.77f;
constexpr float kHeaderFreeRatio = 0.6f;
constexpr int32_t kStatusY = 0x68;
constexpr float kBodyRatio = 1.0f;
constexpr int32_t kColourSelected = 2;
constexpr int32_t kColourOther = 4;

constexpr int32_t kFormatIds[] = {0x4a, 0x4b};
constexpr int32_t kFormatHeights[] = {0x59, 0x6a};
constexpr int32_t kFormatChoiceHeight = 0x80;
constexpr int32_t kIdYes = 0x31;
constexpr int32_t kIdNo = 0x32;
constexpr int32_t kIdUnformatted = 0x2d;
constexpr int32_t kIdNoData = 0x50;
constexpr int32_t kIdStatusUnformatted = 0x51;

class TextEmitter {
public:
    explicit TextEmitter(Frame& frame) : m_frame(frame) {}

    void emit(const TextFrame& text) {
        for (const TextDraw& d : text.draws) {
            if (d.kind != TextDraw::Kind::Glyph) continue;
            Material m;
            m.source = SourceKind::Texture;
            m.texture = kGlyphTexture + d.layout;
            m.coordinates = CoordinateKind::Projective;
            m.sampling = Sampling::ClampToRegion;
            m.bilinear = true;
            m.region = d.glyph.region;
            m.blend = BlendOp::AlphaOver;
            m.gouraud = true;
            std::vector<Vertex> fan;
            for (const GlyphVertex& g : d.glyph.fan) fan.push_back({g.x, g.y, 0, g.s, g.t, g.q, g.colour[0], g.colour[1], g.colour[2], g.colour[3]});
            Pass* last = m_frame.passes.empty() ? nullptr : &m_frame.passes.back();
            if (!last || !m_joined || last->topology != PassTopology::Triangles || !(last->material == m)) {
                Pass pass;
                pass.name = "browser row text";
                pass.topology = PassTopology::Triangles;
                pass.material = m;
                pass.halfLine = true;
                m_frame.passes.push_back(std::move(pass));
                last = &m_frame.passes.back();
            }
            m_joined = true;
            for (size_t i = 1; i + 1 < fan.size(); ++i) {
                last->vertices.push_back(fan[0]);
                last->vertices.push_back(fan[i]);
                last->vertices.push_back(fan[i + 1]);
            }
        }
    }

private:
    Frame& m_frame;
    bool m_joined = false;
};

// HDD OSD 0x255868 with the format at 0x366490: colour code, word, four blanks, colour code, word.
std::string formatChoice(int32_t yesColour, const std::string& yes, int32_t noColour, const std::string& no) {
    return "\x07" "c" + std::to_string(yesColour) + yes + "    \x07" "c" + std::to_string(noColour) + no;
}

template <class A>
std::string concat(Text<A>& text, const std::vector<int32_t>& ids) {
    std::string out;
    for (const int32_t id : ids) out += text.osdString(id);
    return out;
}

}

// HDD OSD 0x2551B0: columns, rows and the three page floats of a page of n items without a scroll top.
template <class A>
PageLayout pageLayout(int32_t n) {
    PageLayout out;
    if (n < 16) out.cols = n < 9 ? (n < 5 ? (n >= 2 ? 2 : 1) : 3) : 4;
    else out.cols = 5;
    out.rows = std::clamp((n + out.cols - 1) / out.cols, 1, 4);
    const auto f = [](int32_t v) { return static_cast<float>(v); };
    out.f0 = A::mul(A::add(A::mul(f(out.cols), 24.0f), 6.0f), 0.5f);
    out.f4 = A::mul(A::add(A::mul(f(out.rows), 24.0f), 4.0f), 0.5f);
    out.d8 = A::add(A::mul(f(out.rows - 1), 40.0f), 160.0f);
    return out;
}

// HDD OSD 0x253FA0: the format id and numbers of a free count.
FreeText freeText(uint32_t kb) {
    FreeText out;
    if (kb >= 10000) {
        out.id = 0x1c0;
        out.args = {static_cast<int32_t>((kb + 0x3ff) >> 10), 0};
        out.count = 1;
    } else if (kb >= 1000) {
        out.id = 0x2f;
        out.args = {static_cast<int32_t>(kb / 1000), static_cast<int32_t>(kb % 1000)};
        out.count = 2;
    } else {
        out.id = 0x2e;
        out.args = {static_cast<int32_t>(kb), 0};
        out.count = 1;
    }
    return out;
}

// HDD OSD 0x253D38: the text ids of a device name.
std::vector<int32_t> titleIds(int32_t device) {
    if (device == 0) return {6};
    if (device == kDeviceHdd) return {0x1a1};
    if (device >= kDeviceFirstCard && device <= 9) return {0x8a, 7 + ((device - kDeviceFirstCard) >> 2)};
    return {};
}

std::string formatFree(const std::string& format, const FreeText& text) {
    std::string out;
    int32_t next = 0;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] == '%' && i + 1 < format.size()) {
            const bool padded = format.compare(i, 4, "%03d") == 0;
            if (padded || format[i + 1] == 'd') {
                const int32_t value = next < text.count ? text.args[static_cast<size_t>(next)] : 0;
                ++next;
                std::string digits = std::to_string(value);
                if (padded && digits.size() < 3) digits.insert(0, 3 - digits.size(), '0');
                out += digits;
                i += padded ? 3 : 1;
                continue;
            }
        }
        out += format[i];
    }
    return out;
}

template <class A>
Devices<A>::Devices(const DeviceSlots& slots, bool pal) : m_slots(slots), m_pal(pal) {
    m_items.push_back({kDeviceHdd, -1, kIcoHdd});
    for (int32_t i = 0; i < 8; ++i)
        if (m_slots[static_cast<size_t>(i)].state != CardState::None) m_items.push_back({i + kDeviceFirstCard, i, kIcoCard});
    m_layout = pageLayout<A>(static_cast<int32_t>(m_items.size()));
    m_pageIn = kPageFadeIn(pal);
    m_rootMotion.assign(m_items.size(), {});
    m_rootScale.assign(m_items.size(), 1.0f);
    enterMotion();
    enterFlarePage();
}

template <class A>
const DeviceSlot* Devices<A>::slotOf(const Item& item) const {
    return item.slot < 0 ? nullptr : &m_slots[static_cast<size_t>(item.slot)];
}

// HDD OSD 0x257860: the grid position of an item.
template <class A>
float Devices<A>::itemX(const PageLayout& layout, int32_t index) {
    const float col = static_cast<float>(index % layout.cols);
    return A::add(A::mul(col, 24.0f), A::add(A::add(-layout.f0, 3.0f), 12.0f));
}

template <class A>
float Devices<A>::itemY(const PageLayout& layout, int32_t index) {
    const float row = static_cast<float>(index / layout.cols);
    return A::add(A::mul(row, 24.0f), A::add(A::add(-layout.f4, 2.0f), 12.0f));
}

template <class A>
bool Devices<A>::selectedIsCard() const {
    return m_page == 0 && m_cursor < count() && m_items[static_cast<size_t>(m_cursor)].slot >= 0;
}

template <class A>
int32_t Devices<A>::pageDevice() const {
    return m_page == 0 ? 0 : m_cardSlot + kDeviceFirstCard;
}

template <class A>
bool Devices<A>::rootCircleReady() const {
    return m_page == 0 && !m_format.isOpen() && m_pageIn == kPageFadeIn(m_pal);
}

template <class A>
void Devices<A>::cursorAndPage(const DevicesInput& in, DevicesOutput& out) {
    const int32_t items = m_page == 0 ? count() : 0;
    RootSoundInput s;
    s.edge = in.pad.pressed;
    s.held = in.pad.held;
    s.repeat = in.pad.repeating;
    s.pal = in.pal;
    s.fadeIn = m_pageIn;
    s.b771 = 1;
    s.b772 = 1;
    s.pageKind = m_page;
    s.pageFlags = m_page == 0 ? 4 : 0;
    s.count = items;
    s.w600 = items;
    s.moveLeft = m_cursor > 0;
    s.moveRight = m_cursor < items - 1;
    if (selectedIsCard()) {
        s.item90 = 2;
        s.itemB0 = m_items[static_cast<size_t>(m_cursor)].ico;
        s.pred = true;
    } else if (m_page == 0 && m_cursor < count()) {
        s.itemB0 = m_items[static_cast<size_t>(m_cursor)].ico;
    }
    rootSounds(s, out.sounds);

    if (m_pageIn != kPageFadeIn(in.pal) || m_slide != 0) return;
    if (in.pad.pressed & browserpad::Circle) {
        if (m_page != 0) {
            startCircle();
            out.popped = true;
        }
        return;
    }
    if (m_page != 0) {
        if (moveSave(in, out)) return;
        if ((in.pad.held & kDetailHeldStops) == 0 && m_guide.gate(kGuideOptions) && (in.pad.pressed & browserpad::Triangle)) openSelected(out);
        return;
    }
    if (items == 0) return;
    if (in.pad.repeating & browserpad::Left) {
        if (m_cursor > 0) --m_cursor;
        return;
    }
    if (in.pad.repeating & browserpad::Right) {
        if (m_cursor < items - 1) ++m_cursor;
        return;
    }
    if (in.pad.repeating & (browserpad::Up | browserpad::Down)) return;
    if (in.pad.held & kHeldStops) return;
    if ((in.pad.pressed & browserpad::Cross) && selectedIsCard()) {
        startCross();
        out.pushed = true;
    }
}

template <class A>
DevicesOutput Devices<A>::step(const DevicesInput& in) {
    DevicesOutput out;
    tickEnd(in.pal);
    tail(in);
    if (in.inputOpen) {
        if (m_detail.active()) m_detail.input(in.pad, in.pal, m_guide, out.sounds);
        else if (m_format.isOpen()) m_format.step(in.pad.pressed, out.sounds);
        else cursorAndPage(in, out);
    }
    applyDetailEvents();
    Transition<A>::tick(m_motion[static_cast<size_t>(m_page)]);
    poseRoot(in.pal);
    flareTick(in.pal);
    m_flare.advanceAngle();
    const bool listEmpty = m_page != 0 && !m_slots[static_cast<size_t>(m_cardSlot)].hasSaves;
    m_empty = listEmpty ? std::min(m_empty + 1, kEmptyFadeMax) : 0;
    m_previousPhase = m_phase;
    // HDD OSD 0x259B14: the selection phase of the next call.
    const float next = A::add(m_phase, kSelectionStep);
    m_phase = next >= kPhaseWrap ? 0.0f : next;
    return out;
}

template <class A>
Mat4 Devices<A>::flarePage() const {
    return m_motion[static_cast<size_t>(m_page)].matrix;
}

template <class A>
TransitionView Devices<A>::transitionView(bool pal) const {
    return {m_pageIn, m_pageStep, m_crossed, m_kindNew, m_kindOld, control(), pal};
}

// HDD OSD 0x253488 from the page-in update: page-in := clamp(page-in + step, 0, full) (0x24DFA8); at 0 the swap 0x2533F0, the page entry
// 0x2555F8 and, after a Circle leave, the restore 0x253018. The frame's draw has run before this, so it runs at the start of the next step.
template <class A>
void Devices<A>::tickEnd(bool pal) {
    m_pageIn = std::clamp(m_pageIn + m_pageStep, 0, kPageFadeIn(pal));
    if (m_pageIn == 0) swapPage();
}

// HDD OSD 0x252B68: byte 0x37073C := 1, step -1, page-in - 1, the new page's kind 0x370748 from the item (+0x690), the page's own kind into
// 0x370750 and 0x370758, the leave target of the page (0x2528D8) and the first leave setter of the cursor item (0x252EE8).
template <class A>
void Devices<A>::startCross() {
    const Item& item = m_items[static_cast<size_t>(m_cursor)];
    m_crossed = true;
    m_pageStep = -1;
    --m_pageIn;
    m_kindNew = item.device;
    m_kindPrev = pageDevice();
    m_kindOld = pageDevice();
    const float x = itemX(m_layout, m_cursor), y = itemY(m_layout, m_cursor);
    Transition<A>::leaveTarget(m_motion[0], x, y, m_flareConstants.transition);
    Transition<A>::leave(m_rootMotion[static_cast<size_t>(m_cursor)], x, m_kindNew, m_flareConstants.transition);
}

// HDD OSD 0x252C48 at the full page-in: byte 0x37073C := 0, step -1, page-in - 1, the page's kind into 0x370750, the kind to go to from
// 0x370758 (which becomes (kind != 0 and kind >= 12)), the cursor into the page record.
template <class A>
void Devices<A>::startCircle() {
    m_savedCursor[static_cast<size_t>(m_cardSlot)] = m_saveCursor;
    m_crossed = false;
    m_pageStep = -1;
    --m_pageIn;
    m_kindOld = pageDevice();
    m_kindNew = m_kindPrev;
    m_kindPrev = m_kindPrev != 0 && m_kindPrev >= 12;
}

// HDD OSD 0x2533F0, 0x2555F8 and, for the Circle leave, 0x253018: the page flips, step 1, the page is entered; the root's cursor item takes
// the return setter of the kind it left.
template <class A>
void Devices<A>::swapPage() {
    const bool toCard = m_page == 0;
    m_pageStep = 1;
    m_empty = 0;
    m_flags = 0;
    if (toCard) {
        const int32_t slot = m_kindNew - kDeviceFirstCard;
        m_page = 1;
        m_cardSlot = slot;
        enterCard(slot);
        if (m_slots[static_cast<size_t>(slot)].state == CardState::Unformatted) {
            m_flags = kFlagUnformatted;
            m_format.open();
        }
    } else {
        m_page = 0;
        m_cardSlot = -1;
    }
    enterMotion();
    enterFlarePage();
    if (!toCard) Transition<A>::restore(m_rootMotion[static_cast<size_t>(m_cursor)], itemX(m_layout, m_cursor), m_kindOld, m_flareConstants.transition);
}

// HDD OSD 0x2555F8: the page's rest vectors at its depth; after a Circle leave (byte 0x37073C is 0) the slide start 0x252A80 from the cursor's cell.
template <class A>
void Devices<A>::enterMotion() {
    const PageLayout layout = m_page == 0 ? m_layout : saveLayout();
    PageMotion& page = m_motion[static_cast<size_t>(m_page)];
    Transition<A>::enter(page, m_flareConstants.transition, layout.d8);
    if (m_crossed) return;
    const int32_t index = m_page == 0 ? m_cursor : m_saveCursor - m_first;
    Transition<A>::slideStart(page, itemX(layout, index), itemY(layout, index), m_flareConstants.transition);
}

// HDD OSD 0x257860 for the root's items: the angles (the 0x400 interpolation or the plain ones), the transition scale, then the appear ramp.
template <class A>
void Devices<A>::poseRoot(bool pal) {
    if (m_page != 0) return;
    const TransitionView view = transitionView(pal);
    for (size_t i = 0; i < m_rootMotion.size(); ++i) {
        Transition<A>::pose(m_rootMotion[i], pal, m_flareConstants.transition.itemAngle);
        const float scale = Transition<A>::scale(view, static_cast<int32_t>(i) == m_cursor);
        m_rootScale[i] = Transition<A>::appear(scale, i < m_rootAppear.size() ? m_rootAppear[i] : 0, pal);
    }
}

template <class A>
void Devices<A>::changeMode(int32_t mode) {
    m_flare.pageChange(mode, flarePage());
}

// HDD OSD 0x2555F8 through 0x2546D8: the page's setup, the appear counters of the root's items at 0.
template <class A>
void Devices<A>::enterFlarePage() {
    const int32_t items = m_page == 0 ? count() : m_slots[static_cast<size_t>(m_cardSlot)].listCount;
    if (m_page == 0) m_rootAppear.assign(m_items.size(), 0);
    m_flare.enterPage(flarePage(), items == 0);
}

template <class A>
void Devices<A>::setFlare(const FlareConstants& constants, const Mat4& viewProjection) {
    m_flareConstants = constants;
    m_flareView = viewProjection;
    m_flare = Flare<A>(constants);
    enterMotion();
    enterFlarePage();
}

// HDD OSD 0x250A40 with the cursor item's record: the page, the item's flag bit 4, count, appear counter (+0xAC) and vector
// (+0x10, the grid cell of the cursor relative to the first record), the slide word and its float.
template <class A>
void Devices<A>::flareTick(bool pal) {
    const bool root = m_page == 0;
    const PageLayout layout = root ? m_layout : saveLayout();
    FlareGrid g;
    g.cursor = flareItem();
    g.first = root ? 0 : m_first;
    g.cols = layout.cols;
    g.rows = layout.rows;
    g.f0 = layout.f0;
    g.f4 = layout.f4;
    g.page = flarePage();
    g.slide = m_slide;
    g.slideFloat = Flare<A>::slideFloat(m_slide, pal);
    const size_t at = g.cursor < 0 ? 0 : static_cast<size_t>(g.cursor);
    if (root) {
        g.count = count();
        g.flagged = g.cursor >= 0 && g.cursor < count();
        g.appear = at < m_rootAppear.size() ? m_rootAppear[at] : 0;
    } else {
        const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
        g.count = slot.listCount;
        g.flagged = g.cursor >= 0 && at < slot.saves.size() && (slot.saves[at].flags & kFlagTitled) != 0;
        g.appear = at < m_appear.size() ? m_appear[at] : 0;
    }
    const int32_t index = g.cursor - g.first;
    g.item = {itemX(layout, index), itemY(layout, index), 0.0f, 1.0f};
    m_flare.tick({m_pageIn, pal}, g);
    if (root) {
        const int32_t full = pal ? kAppearPal : kAppear;
        for (int32_t& a : m_rootAppear) a = std::min(a + 1, full);
    }
}

// HDD OSD 0x2599C8 (the four calls of 0x250B00): in mode 0 with the cursor in the visible window (0x4DB4F0) after the cursor's
// mesh; in the other modes, or with the cursor in the first five rows of the list, before the meshes; otherwise after them.
template <class A>
FlareSlot Devices<A>::flareSlot() const {
    const bool root = m_page == 0;
    const int32_t first = root ? 0 : m_first;
    const int32_t total = root ? count() : m_slots[static_cast<size_t>(m_cardSlot)].listCount;
    const int32_t window = std::min(total - first, kWindowRecords);
    const int32_t cursor = flareItem();
    if (control() != kControlGrid) return FlareSlot::BeforeItems;
    if (cursor >= first && cursor < first + window) return FlareSlot::AfterCursor;
    if (cursor - first < 5 && cursor >= kFloor) return FlareSlot::BeforeItems;
    return FlareSlot::AfterItems;
}

template <class A>
void Devices<A>::tail(const DevicesInput& in) {
    m_detail.tail(in.pal, m_guide);
    if (m_page != 0) {
        IconDraw<A>::headerUpdate(m_header, {m_pageIn, m_pageStep, in.pal});
        if (m_slide != 0) m_slide += m_slide > 0 ? -1 : 1;
        const int32_t full = in.pal ? kAppearPal : kAppear;
        const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
        for (size_t i = 0; i < m_appear.size(); ++i) {
            const int32_t index = static_cast<int32_t>(i);
            if (index >= m_first && index <= m_first + kWindowLast && (slot.saves[i].flags & kFlagTitled) != 0) m_appear[i] = std::min(m_appear[i] + 1, full);
        }
    }
    if (m_detail.active()) return;
    m_guide.enable(kGuideBack);
    m_guide.disable(kGuideEnter);
    const SaveRecord* save = selectedSave();
    const bool options = m_page == 0 ? !in.dialogActive : control() != kControlFocus && !m_format.isOpen() && m_pageIn == kPageFadeIn(in.pal) && save && detailMode(*save);
    if (options) m_guide.enable(kGuideOptions);
    else m_guide.disable(kGuideOptions);
}

// HDD OSD 0x23D910 (the size lands in the record), 0x2496F0..0x249928 (a copy changes the target card) and 0x257FD0 (the record leaves the grid).
template <class A>
void Devices<A>::applyDetailEvents() {
    const OptionEvents e = m_detail.takeEvents();
    if (m_page == 0) return;
    DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
    if (e.size >= 0 && m_saveCursor >= 0 && m_saveCursor < static_cast<int32_t>(slot.saves.size())) slot.saves[static_cast<size_t>(m_saveCursor)].sizeKb = e.size;
    if (e.reloadTarget >= 0 && m_reload) m_slots[static_cast<size_t>(e.reloadTarget)] = m_reload(e.reloadTarget);
    if (!e.removed || !m_reload) return;
    slot = m_reload(m_cardSlot);
    const auto at = static_cast<size_t>(m_saveCursor);
    if (at < m_appear.size()) m_appear.erase(m_appear.begin() + static_cast<std::ptrdiff_t>(at));
    m_appear.resize(slot.saves.size(), 0);
    const auto left = static_cast<int32_t>(slot.saves.size());
    m_saveCursor = std::clamp(m_saveCursor, 0, std::max(left - 1, 0));
    m_first = std::clamp(m_first, 0, std::max(left - 1, 0));
}

template <class A>
const SaveRecord* Devices<A>::selectedSave() const {
    if (m_page == 0) return nullptr;
    const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
    if (m_saveCursor < 0 || m_saveCursor >= static_cast<int32_t>(slot.saves.size())) return nullptr;
    return &slot.saves[static_cast<size_t>(m_saveCursor)];
}

// HDD OSD 0x2546D8: the saved cursor when it lies in the window first..first+19, else first.
template <class A>
void Devices<A>::enterCard(int32_t slot) {
    m_first = 0;
    m_slide = 0;
    const int32_t saved = m_savedCursor[static_cast<size_t>(slot)];
    m_saveCursor = saved >= m_first && saved <= m_first + kWindowLast ? saved : m_first;
    m_appear.assign(m_slots[static_cast<size_t>(slot)].saves.size(), 0);
    m_header = {};
    m_header.flags = kIconFlagsHeader;
    m_header.mode = kIcoCard;
}

// HDD OSD 0x254A00..0x254F80 with the floor 0 and a card device: Left, Right, Up, Down in that order, the window scrolled
// by a row when the cursor leaves rows 0..3; Left or Up at the floor sets 0x3706D0 to 2 (0x250768(2)), where Left and Up
// are blocked and Right or Down put the cursor on the floor and set it back to 0.
template <class A>
bool Devices<A>::moveSave(const DevicesInput& in, DevicesOutput& out) {
    const uint32_t r = in.pad.repeating;
    if ((r & (browserpad::Left | browserpad::Right | browserpad::Up | browserpad::Down)) == 0) return false;
    const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
    const int32_t records = static_cast<int32_t>(slot.saves.size());
    if (slot.listCount == 0 || records == 0) return true;
    const int32_t n = std::min(slot.listCount, records);
    const int32_t cols = std::min(saveLayout().cols, records);
    const int32_t slide = in.pal ? kSlidePal : kSlide;
    const int32_t c = m_saveCursor;
    if (control() == kControlFocus) {
        if (r & (browserpad::Left | browserpad::Up)) return true;
        m_saveCursor = kFloor;
        changeMode(kControlGrid);
        browserSend(out.sounds, 6);
        return true;
    }
    const auto scroll = [this](int32_t rows, int32_t slide) {
        m_first += rows;
        m_slide = slide;
    };
    const auto focus = [this, &out] {
        changeMode(kControlFocus);
        browserSend(out.sounds, 6);
        return true;
    };
    if (r & browserpad::Left) {
        if (c == kFloor) return focus();
        if (c < kFloor) return true;
        if (c == m_first) scroll(-cols, -slide);
        m_saveCursor = c - 1;
    } else if (r & browserpad::Right) {
        if (c >= n - 1) return true;
        if (c == m_first + kWindowLast) scroll(cols, slide);
        m_saveCursor = c + 1;
    } else if (r & browserpad::Up) {
        if (c - m_first % cols < cols) return c == kFloor ? focus() : true;
        if (c - cols < m_first) scroll(-cols, -slide);
        m_saveCursor = c - cols;
    } else {
        if (m_first + kWindowRecords < n && c >= m_first + kWindowRows) scroll(cols, slide);
        else if (c >= n - ((n - m_first - 1) % cols + 1)) return true;
        m_saveCursor = std::min(n - 1, c + cols);
    }
    browserSend(out.sounds, 6);
    return true;
}

// HDD OSD 0x257370, view modes 1 and 2: alpha 8 * appear (PAL 128 * appear / 14) on the page, 128 * (base - c) / base
// (base 15, PAL 12) under the detail page; nothing for kind 0x13, flag 4 clear or an empty list.
template <class A>
std::optional<RightSaveTitle> Devices<A>::saveTitle() const {
    const SaveRecord* save = selectedSave();
    if (!save || control() == kControlFocus || m_slots[static_cast<size_t>(m_cardSlot)].listCount == 0) return std::nullopt;
    if (save->kind == kKindNoTitle || (save->flags & kFlagTitled) == 0) return std::nullopt;
    RightSaveTitle out;
    const std::string text = save->title;
    const bool two = save->lines == 2 && save->lineBreak >= 0 && static_cast<size_t>(save->lineBreak) <= kTitleBytes;
    out.first = (two ? text.substr(0, static_cast<size_t>(save->lineBreak)) : text).substr(0, kTitleBytes);
    out.second = two ? text.substr(static_cast<size_t>(save->lineBreak)).substr(0, kTitleBytes) : std::string{};
    out.line = save->kind == kKindLine || save->kind == kKindLine + 1;
    if (m_detail.active()) {
        const int32_t base = m_pal ? 12 : 15;
        out.alpha = std::max(128 * (base - m_detail.count()) / base, 0);
    } else {
        const int32_t appear = m_appear[static_cast<size_t>(m_saveCursor)];
        out.alpha = std::max(m_pal ? 128 * appear / kAppearPal : 8 * appear, 0);
    }
    return out;
}

template <class A>
void Devices<A>::openSelected(DevicesOutput& out) {
    const SaveRecord* save = selectedSave();
    if (!save || detailMode(*save) != 0) return;
    DetailSettings settings = m_detailSettings;
    settings.pal = m_pal;
    settings.device = pageDevice();
    std::optional<DetailPage> page = openDetail(*save, settings);
    if (!page) return;
    m_detail.open(std::move(*page), m_guide);
    m_detail.bind(&m_host, m_cardSlot, *save);
    browserSend(out.sounds, 4);
}

template <class A>
std::vector<int32_t> Devices<A>::leftTitleIds() const {
    if (m_page == 0) return titleIds(0);
    return {};
}

template <class A>
std::vector<int32_t> Devices<A>::rightTitleIds() const {
    if (m_page != 0 || m_cursor >= count()) return {};
    return titleIds(m_items[static_cast<size_t>(m_cursor)].device);
}

// HDD OSD 0x2551B0 with n = the list count minus the first record (the first is 0 on entering the page).
template <class A>
PageLayout Devices<A>::saveLayout() const {
    if (m_page == 0) return m_layout;
    return pageLayout<A>(m_slots[static_cast<size_t>(m_cardSlot)].listCount);
}

template <class A>
std::vector<SaveItem> Devices<A>::saveItems() const {
    std::vector<SaveItem> out;
    if (m_page == 0) return out;
    const PageLayout layout = saveLayout();
    const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
    const TransitionView view = transitionView(m_pal);
    for (size_t i = 0; i < slot.saves.size(); ++i) {
        const int32_t index = static_cast<int32_t>(i);
        out.push_back({index, itemX(layout, index), itemY(layout, index), &slot.saves[i], m_appear[i], m_pal ? kAppearPal : kAppear, Transition<A>::scale(view, index == m_saveCursor)});
    }
    return out;
}

template <class A>
std::vector<DeviceIcon> Devices<A>::icons() const {
    std::vector<DeviceIcon> out;
    if (m_page != 0) {
        const IconHeaderGate gate{pageDevice(), m_detail.count(), m_detail.active() ? kViewDetail : kViewGrid, 0, m_pal};
        if (iconHeaderSkipped(gate)) return out;
        DeviceIcon header;
        header.item = m_header;
        header.role = DeviceIcon::Role::Header;
        header.device = pageDevice();
        header.slot = m_cardSlot;
        header.ico = kIcoCard;
        header.state = m_slots[static_cast<size_t>(m_cardSlot)].state;
        header.selected = true;
        header.phase = m_phase;
        header.previousPhase = m_previousPhase;
        out.push_back(header);
        return out;
    }
    for (int32_t i = 0; i < count(); ++i) {
        const Item& item = m_items[static_cast<size_t>(i)];
        DeviceIcon icon;
        icon.index = i;
        icon.device = item.device;
        icon.slot = item.slot;
        icon.ico = item.ico;
        const DeviceSlot* slot = slotOf(item);
        icon.state = slot ? slot->state : CardState::None;
        icon.selected = i == m_cursor;
        icon.x = itemX(m_layout, i);
        icon.y = itemY(m_layout, i);
        icon.angles = m_rootMotion[static_cast<size_t>(i)].angles;
        icon.scale = m_rootScale[static_cast<size_t>(i)];
        icon.phase = m_phase;
        icon.previousPhase = m_previousPhase;
        icon.lightIndex = i;
        out.push_back(icon);
    }
    return out;
}

template <class A>
void Devices<A>::drawIcons(Frame& frame, const IconDrawer& drawer) const {
    if (!drawer) return;
    for (const DeviceIcon& icon : icons()) drawer(frame, icon);
}

// HDD OSD 0x2516F0: the status line id and its fade alpha.
template <class A>
std::optional<StatusLine> Devices<A>::statusLine() const {
    if (m_page == 0 || m_pal || m_slots[static_cast<size_t>(m_cardSlot)].hasSaves) return std::nullopt;
    const int32_t ramp = 100 * m_empty / kEmptyFadeMax;
    const int32_t alpha = ramp * (m_pageIn - kStatusAlphaOpen) / kStatusAlphaSpan;
    if (m_empty == 0 || alpha <= 0) return std::nullopt;
    return StatusLine{(m_flags & kFlagUnformatted) ? kIdStatusUnformatted : kIdNoData, std::min(alpha, 0x80)};
}

template <class A>
void Devices<A>::drawText(Text<A>& text, Frame& frame, int32_t width) const {
    TextFrame out;
    if (m_page != 0) {
        const DeviceSlot& slot = m_slots[static_cast<size_t>(m_cardSlot)];
        const int32_t headerAlpha = m_detail.active() ? detailHeaderAlpha(m_detail.count(), m_pal) : Chrome<A>::titleAlpha(m_pageIn);
        if (headerAlpha > 0) {
            text.putAt(concat(text, titleIds(pageDevice())), static_cast<int32_t>(kHeaderX), kHeaderNameY, 0x6e, 0x6e, 0, headerAlpha, kHeaderNameRatio, out);
            const std::string line = slot.state == CardState::Formatted ? formatFree(text.osdString(freeText(slot.kb).id), freeText(slot.kb)) : text.osdString(kIdUnformatted);
            text.putAt(line, static_cast<int32_t>(kHeaderX), kHeaderFreeY, 0x6e, 0x6e, 0, headerAlpha, kHeaderFreeRatio, out);
        }
        const std::optional<StatusLine> status = statusLine();
        if (status && m_format.isOpen()) {
            const int32_t alpha = status->alpha;
            for (int32_t i = 0; i < 2; ++i) {
                const std::string line = text.osdString(kFormatIds[i]);
                text.putAt(line, width / 2 - text.widthAt(line, kBodyRatio) / 2, kFormatHeights[i], 0x60, 0x60, 0x60, alpha, kBodyRatio, out);
            }
            const bool yesSelected = m_format.answer() == 1;
            const std::string choice = formatChoice(yesSelected ? kColourSelected : kColourOther, text.osdString(kIdYes), yesSelected ? kColourOther : kColourSelected, text.osdString(kIdNo));
            text.putAt(choice, width / 2 - text.widthAt(choice, kBodyRatio) / 2, kFormatChoiceHeight, 0x60, 0x60, 0x60, alpha, kBodyRatio, out);
        } else if (status && !m_format.isOpen()) {
            const std::string line = text.osdString(status->id);
            text.putAt(line, width / 2 - text.widthAt(line, kBodyRatio) / 2, kStatusY, 0x60, 0x60, 0x60, status->alpha, kBodyRatio, out);
        }
    }
    TextEmitter emitter(frame);
    emitter.emit(out);
    text.assignGlyphs(frame);
}

#ifndef SCENE_NATIVE_ONLY
template PageLayout pageLayout<EeArithmetic>(int32_t);
template class Devices<EeArithmetic>;
#endif
template PageLayout pageLayout<NativeArithmetic>(int32_t);
template class Devices<NativeArithmetic>;

}
