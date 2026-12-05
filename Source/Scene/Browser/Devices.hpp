#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Sound.hpp"
#include "Scene/Text/Text.hpp"
#include "Scene/Browser/Chrome.hpp"
#include "Scene/Browser/DetailInput.hpp"
#include "Scene/Browser/Dialog.hpp"
#include "Scene/Browser/Flare.hpp"
#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Browser/Saves.hpp"
#include "Scene/Browser/Shell.hpp"

namespace scene::browser {

enum class CardState { None, Unformatted, Formatted };

struct DeviceSlot {
    CardState state = CardState::None;
    uint32_t kb = 0;
    bool hasSaves = false;
    int32_t listCount = 0;
    std::vector<SaveRecord> saves;
};

using DeviceSlots = std::array<DeviceSlot, 8>;

constexpr int32_t kIcoCard = 3;
constexpr int32_t kIcoHdd = 13;
constexpr int32_t kDeviceHdd = 1;
constexpr int32_t kDeviceFirstCard = 2;
constexpr int32_t kFlagUnformatted = 8;

struct PageLayout {
    int32_t cols = 1, rows = 1;
    float f0 = 0, f4 = 0, d8 = 0;
};

struct SaveItem {
    int32_t index = 0;
    float x = 0, y = 0;
    const SaveRecord* record = nullptr;
    int32_t appear = 0;
    int32_t appearFull = 16;
    float transition = 1.0f;
};

struct StatusLine {
    int32_t id = 0;
    int32_t alpha = 0;
};

struct FreeText {
    int32_t id = 0;
    std::array<int32_t, 2> args{};
    int32_t count = 0;
};

struct DeviceIcon {
    enum class Role { Row, Header };
    Role role = Role::Row;
    int32_t index = 0;
    int32_t device = 0;
    int32_t slot = -1;
    int32_t ico = 0;
    CardState state = CardState::None;
    bool selected = false;
    float x = 0, y = 0;
    float phase = 0, previousPhase = 0;
    std::array<float, 3> angles{};
    float scale = 1.0f;
    int32_t lightIndex = 0;
    IconItem item;
};

using IconDrawer = std::function<void(Frame&, const DeviceIcon&)>;

enum class FlareSlot { BeforeItems, AfterCursor, AfterItems };

struct DevicesInput {
    PadWords pad;
    bool pal = false;
    bool inputOpen = true;
    bool dialogActive = false;
};

struct DevicesOutput {
    std::vector<SoundCommand> sounds;
    bool pushed = false;
    bool popped = false;
};

template <class A>
PageLayout pageLayout(int32_t n);
FreeText freeText(uint32_t kb);
std::vector<int32_t> titleIds(int32_t device);
std::string formatFree(const std::string& format, const FreeText& text);

template <class A>
class Devices {
public:
    Devices(const DeviceSlots& slots, bool pal);

    DevicesOutput step(const DevicesInput& in);

    bool rootCircleReady() const;
    bool onRoot() const { return m_page == 0; }
    int32_t pageIn() const { return m_pageIn; }
    int32_t pageStep() const { return m_pageStep; }
    const Mat4& pageMatrix() const { return m_motion[static_cast<size_t>(m_page)].matrix; }
    int32_t cursor() const { return m_cursor; }
    int32_t count() const { return static_cast<int32_t>(m_items.size()); }
    int32_t pageDevice() const;
    int32_t pageFlags() const { return m_flags; }
    const PageLayout& layout() const { return m_layout; }
    const FormatDialog& formatDialog() const { return m_format; }
    float phase() const { return m_phase; }

    std::vector<int32_t> leftTitleIds() const;
    std::vector<int32_t> rightTitleIds() const;
    PageLayout saveLayout() const;
    std::vector<SaveItem> saveItems() const;
    std::vector<DeviceIcon> icons() const;
    void drawIcons(Frame& frame, const IconDrawer& drawer) const;
    std::optional<StatusLine> statusLine() const;
    const GuideRamp& guide() const { return m_guide; }
    const DetailFlow& detail() const { return m_detail; }
    void advanceDetailTimers() { m_detail.advanceTimers(m_pal); }
    void setDetailSettings(const DetailSettings& settings) { m_detailSettings = settings; }
    void setOptionHost(OptionHost host, std::function<DeviceSlot(int32_t)> reload) {
        m_host = std::move(host);
        m_reload = std::move(reload);
    }
    void setDetailHintPhase(float phase) { m_detail.setHintPhase(phase); }
    int32_t cardSlot() const { return m_cardSlot; }
    const SaveRecord* selectedSave() const;
    int32_t saveCursor() const { return m_saveCursor; }
    int32_t saveFirst() const { return m_first; }
    bool saveFocus() const { return m_flare.mode() != kFlareGrid; }
    std::optional<RightSaveTitle> saveTitle() const;
    void drawText(Text<A>& text, Frame& frame, int32_t width) const;
    void setFlare(const FlareConstants& constants, const Mat4& viewProjection);
    const Flare<A>& flare() const { return m_flare; }
    int32_t flareItem() const { return m_page == 0 ? m_cursor : m_saveCursor; }
    FlareSlot flareSlot() const;
    void drawFlare(Frame& frame) const { m_flare.draw(frame, m_flareView); }

private:
    struct Item {
        int32_t device = 0;
        int32_t slot = -1;
        int32_t ico = 0;
    };

    const DeviceSlot* slotOf(const Item& item) const;
    static float itemX(const PageLayout& layout, int32_t index);
    static float itemY(const PageLayout& layout, int32_t index);
    void cursorAndPage(const DevicesInput& in, DevicesOutput& out);
    bool selectedIsCard() const;
    void tail(const DevicesInput& in);
    void openSelected(DevicesOutput& out);
    bool moveSave(const DevicesInput& in, DevicesOutput& out);
    void enterCard(int32_t slot);
    void applyDetailEvents();
    int32_t control() const { return m_flare.mode(); }
    void changeMode(int32_t mode);
    void enterFlarePage();
    Mat4 flarePage() const;
    void flareTick(bool pal);
    void tickEnd(bool pal);
    void startCross();
    void startCircle();
    void swapPage();
    void enterMotion();
    void poseRoot(bool pal);
    TransitionView transitionView(bool pal) const;

    DeviceSlots m_slots;
    bool m_pal;
    std::vector<Item> m_items;
    PageLayout m_layout;
    int32_t m_page = 0;
    int32_t m_cursor = 0;
    int32_t m_flags = 0;
    int32_t m_pageIn = 0;
    int32_t m_pageStep = 1;
    bool m_crossed = true;
    int32_t m_kindNew = 0, m_kindOld = 0xb, m_kindPrev = 0xb;
    std::array<PageMotion, 2> m_motion;
    std::vector<ItemMotion> m_rootMotion;
    std::vector<float> m_rootScale;
    int32_t m_empty = 0;
    int32_t m_cardSlot = -1;
    float m_phase = 0, m_previousPhase = 0;
    FormatDialog m_format;
    GuideRamp m_guide;
    DetailFlow m_detail;
    DetailSettings m_detailSettings;
    OptionHost m_host;
    std::function<DeviceSlot(int32_t)> m_reload;
    int32_t m_saveCursor = 0;
    int32_t m_first = 0;
    int32_t m_slide = 0;
    std::array<int32_t, 8> m_savedCursor{};
    std::vector<int32_t> m_appear;
    std::vector<int32_t> m_rootAppear;
    FlareConstants m_flareConstants;
    Flare<A> m_flare;
    Mat4 m_flareView = Matrix<EeArithmetic>::identity();
    IconItem m_header;
};

extern template class Devices<EeArithmetic>;
extern template class Devices<NativeArithmetic>;

}
