#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Scene/Clock/ClockConstants.hpp"
#include "Scene/Clock/ClockState.hpp"
#include "Scene/Menus/Cubes.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Clock/FrameHead.hpp"
#include "Scene/Menus/MenuTypes.hpp"
#include "Scene/Menus/Menus.hpp"
#include "Scene/Clock/Orbs.hpp"
#include "Scene/Clock/Rods.hpp"
#include "Scene/Sound.hpp"
#include "Scene/Text/Text.hpp"

namespace scene {

// What the menus add to the clock screen: their state, the cubes' state and mesh, the configuration items (item 0 is
// items[0]) and the options.
struct MenusInputs {
    MenusState menus;
    CubeState cubes;
    RodMesh cubeMesh;
    ConfigItems items{};
    MenusOptions options;
};

// The clock's state at a frame's entry: what the logic, the head, the rods and the orbs carry,
// and what stays constant. ClockState owns eased.fraction and vignetteRamp; the copy in HeadState is not read.
struct ClockInputs {
    ClockState state;
    HeadState head;
    RodRecord rodTemplate;
    OrbState orbs;
    RodMesh mesh;
    ClockConstants constants;
    // The text: the font file FNTOSD and the program's ELF, and the font state carried. Without the
    // two files the frame has no text.
    std::shared_ptr<const Font> font;
    std::shared_ptr<const ProgramImage> program;
    TextInputs text;
    std::optional<MenusInputs> menus;            // absent: the clock screen alone, as before
    bool passNames = true;                       // false: the passes carry no names (labels, trace and parity read them)
};

// What comes from outside the clock each frame: the time keeper, the field flag, the display buffer
// drawn to, configuration item 0, and configuration items 6 to 0xB (the date and time the text shows).
struct FrameInputs {
    ClockTime time;
    int32_t field = 0;
    int32_t displayIndex = 0;
    int32_t item0 = 0;
    ClockItems items;
    MenuExternals menu;                          // pad, disc, configDirty, rtcMirror, mechaconParam
    std::optional<ConfigItems> configItems;      // items 1..0x13 external; item 0 the model's when the gate is modelled
    std::optional<int32_t> timeFilled;           // the time keeper's word
    std::optional<TextRamps> textRamps;          // the words of the text's alpha rules the menus' unmodelled code writes (panel flags, the dialog ramp)
    bool threadStep = true;                      // run between() first; false for a frame recorded after it (frame 0)
};

// The clock screen's parts: camera; head; rods, orbs and the
// two extra passes; overlay; trips after the rods; bars; text (date and time, button hint); column; then the state step.
// With menus: the externals in, between(), then after the trips the cubes, the menu ramp step, the menus and the pages' text,
// and endOfFrame last.
class Clock {
public:
    explicit Clock(const ClockInputs& inputs);
    Frame frame(const FrameInputs& in);

    const ClockState& state() const { return m_state; }
    const HeadState& head() const { return m_head.state(); }
    const OrbState& orbs() const { return m_orbs; }
    const RodRecord& rodTemplate() const { return m_rods.rodTemplate(); }
    const Text* text() const { return m_text ? &*m_text : nullptr; }
    // The strings of the last frame, as handed to the font code.
    const std::vector<StringRun>& strings() const { return m_strings; }
    const MenusState* menus() const { return m_menus ? &m_menusState : nullptr; }
    const CubeState* cubes() const { return m_menus ? &m_cubeState : nullptr; }
    const ConfigItems& items() const { return m_items; }
    int32_t width() const { return m_constants.width; }
    int32_t height() const { return m_constants.height; }
    const MenuExternals& externals() const { return m_external; }
    // The model's notes of the last frame (what it does not cover).
    const std::vector<std::string>& notes() const { return m_notes; }
    const std::vector<SoundCommand>& sounds() const { return m_sounds; }
    const std::optional<DateWords>& rtcWrite() const { return m_rtcWrite; }

private:
    MenuWorld menuWorld();
    ClockState m_state;
    FrameHead m_head;
    Rods m_rods;
    OrbState m_orbs;
    ClockConstants m_constants;
    std::optional<Text> m_text;
    std::vector<StringRun> m_strings;
    std::optional<Menus> m_menus;
    std::optional<Cubes> m_cubes;
    MenusState m_menusState;
    CubeState m_cubeState;
    ConfigItems m_items{};
    MenuExternals m_external;
    TextRamps m_textRamps;
    bool m_passNames;
    std::vector<std::string> m_notes;
    std::vector<uint32_t> m_unmodelled;
    std::vector<SoundCommand> m_sounds;
    std::optional<DateWords> m_rtcWrite;
};


}
