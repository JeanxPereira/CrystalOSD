#pragma once
#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "App/Host/HostInputs.hpp"
#include "App/Screens/BrowserIcons.hpp"
#include "App/Screens/Screen.hpp"
#include "Assets/IconImage.hpp"
#include "Assets/MemoryCard.hpp"
#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Text/Text.hpp"
#include "Scene/Browser/Chrome.hpp"
#include "Scene/Browser/Devices.hpp"
#include "Scene/Browser/PadRepeat.hpp"
#include "Scene/Browser/Shell.hpp"

namespace app {

struct BrowserText {
    std::shared_ptr<const scene::Font> font;
    std::shared_ptr<const scene::TextData> textData;
    std::shared_ptr<const scene::MenuData> menuData;
    std::shared_ptr<const scene::browser::BrowserData> data;
    scene::TextInputs inputs;
    std::shared_ptr<const assets::IconImage> icons;
};

class BrowserScreen : public FrameSource {
public:
    BrowserScreen(bool pal, const CardPaths& cards, const BrowserText& text);

    void setPad(const scene::PadWords& pad) {
        m_pad = pad;
        m_pad.repeating = m_repeat.step(pad.held, pad.pressed, m_pal);
    }
    void setRootCircleReady(bool ready) { m_rootCircleReady = ready; }
    void step() override;
    scene::Frame& frame() override { return m_frame; }
    bool done() const override { return m_leave; }
    void setWidth(int32_t width) override { m_width = width; }

    const std::vector<scene::SoundCommand>& sounds() const { return m_sounds; }
    bool spdifPushed() const { return m_spdif; }
    int previousModule() const { return m_previousModule; }
    const scene::browser::Shell& shell() const { return m_shell; }
    const CardPaths& cards() const { return m_cards; }
    const scene::browser::Devices& devices() const { return m_devices; }
    void setIconDrawer(scene::browser::IconDrawer drawer) { m_iconDrawer = std::move(drawer); }
    std::vector<IconUpload> takeIconUploads() { return m_icons ? m_icons->takeUploads() : std::vector<IconUpload>{}; }

private:
    void compose(int fadeCounter, int fadeAlpha);
    void drawDetail(scene::Frame& frame, const scene::browser::ChromeState& state);
    void drawIcons(scene::Frame& frame);
    assets::MemoryCard* cardImage(int32_t slot);
    scene::browser::OptionHost optionHost();

    bool m_pal;
    CardPaths m_cards;
    scene::browser::DeviceSlots m_slots;
    scene::browser::Shell m_shell;
    scene::browser::Devices m_devices;
    scene::browser::IconDrawer m_iconDrawer;
    std::optional<BrowserIcons> m_icons;
    std::array<std::optional<assets::MemoryCard>, 8> m_cardImages;
    std::array<bool, 8> m_cardTried{};
    std::optional<scene::Text> m_text;
    std::optional<scene::browser::Chrome> m_chrome;
    std::optional<scene::browser::DetailConstants> m_detailConstants;
    scene::PadWords m_pad;
    scene::browser::PadRepeat m_repeat;
    bool m_rootCircleReady = true;
    int32_t m_width = scene::kLayoutWidth;
    bool m_leave = false;
    bool m_spdif = false;
    int m_previousModule = 0;
    std::vector<scene::SoundCommand> m_sounds;
    scene::Frame m_frame;
};

}
