#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Sound.hpp"
#include "Scene/browser/Dialog.hpp"

namespace scene::browser {

struct Slots {
    std::array<bool, 8> present{};
};

constexpr int32_t kFadeLength(bool pal) { return pal ? 0x4B : 0x5A; }
constexpr int32_t kLeaveLimit(bool pal) { return pal ? 0x4C : 0x5B; }
constexpr int32_t kPageFadeIn(bool pal) { return pal ? 0x15 : 0x1A; }
constexpr uint32_t kHandOffFrames(bool pal) { return pal ? 4 : 5; }

constexpr int32_t kDestinationClock = 2;
constexpr int32_t kPreviousBrowser = 3;
constexpr int32_t kExecuteNone = -1;

constexpr uint16_t kSpdifRemoteId = 0x8070;
constexpr uint16_t kSpdifRemoteA2 = 0xA;

struct ShellInput {
    uint32_t padEdge = 0;
    uint32_t padHeld = 0;
    int discState = 0;
    bool pal = false;
    bool rootCircleReady = false;
    bool ioBusy = false;
};

struct ShellOutput {
    std::vector<SoundCommand> sounds;
    bool leave = false;
    int destModule = 0;
    int previousModule = 0;
    int fadeAlpha = -1;
    bool requested = false;
};

struct FadeWords {
    int32_t state = 0, count = 0, length = 0;
};

struct ErrorStatus {
    int32_t dvd = 0, hdd = 0;
};

template <class A>
class Shell {
public:
    Shell(const Slots& slots, bool pal);
    ShellOutput step(const ShellInput& in);

    const Slots& slots() const { return m_slots; }
    bool pal() const { return m_pal; }
    int32_t leaveCounter() const { return m_leave; }
    bool leaving() const { return m_leave != 0; }
    const FadeWords& fade() const { return m_fade; }
    const ErrorDialog& dialog() const { return m_dialog; }
    const ErrorStatus& status() const { return m_status; }
    bool inputOpen(const ShellInput& in) const;

private:
    Slots m_slots;
    bool m_pal;
    int32_t m_leave = 0;
    int32_t m_dest = 0, m_exec = 0;
    FadeWords m_fade;
    ErrorDialog m_dialog;
    ErrorStatus m_status;
    bool m_spdifPending = true;
};

constexpr bool browserGate(uint32_t w740, uint32_t view, uint32_t w460) { return w740 != 0xA || view == 3 || (view == 2 && w460 == 2); }

struct RootSoundInput {
    uint32_t edge = 0, held = 0, repeat = 0;
    bool pal = false;
    int32_t w820 = 0, fadeIn = 0, w858 = 0, w85c = 0, w6d0 = 0;
    uint8_t b678 = 0, b771 = 0, b772 = 0, b773 = 0;
    int32_t pageKind = 0, pageFlags = 0, poppedKind = 0;
    int32_t count = 0, w600 = 0, w604 = 0;
    int32_t moveLeft = 0, moveRight = 0, moveUp = 0, moveDown = 0;
    uint32_t item90 = 0;
    int32_t itemB0 = 0, item690 = 0;
    bool pred = false;
};

void rootSounds(const RootSoundInput& in, std::vector<SoundCommand>& out);

}
