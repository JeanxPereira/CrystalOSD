#include "Scene/Browser/Shell.hpp"

namespace scene::browser {

namespace {

constexpr uint32_t kHeldStops = browserpad::Up | browserpad::Down | browserpad::Left | browserpad::Right | browserpad::Circle;
constexpr uint32_t kTriangleItemBits = 0x10020;

bool has(uint32_t word, uint32_t bits) { return (word & bits) == bits; }

void fadeStart(FadeWords& fade, int32_t want, int32_t length) {
    if (fade.state == want) return;
    fade = {want, length, length};
}

int fadeStep(FadeWords& fade) {
    int alpha;
    if (fade.state == 1) {
        alpha = 0x80;
    } else {
        const int32_t part = fade.length == 0 ? 0 : static_cast<int32_t>(static_cast<uint32_t>(fade.count) << 7) / fade.length;
        alpha = fade.state == 2 ? part : 0x80 - part;
        if (fade.count == 0) {
            if (fade.state == 2) {
                fade.state = 0;
                return -1;
            }
            if (fade.state == 3) fade.state = 1;
        }
        fade.count -= 1;
    }
    return alpha;
}

}

template <class A>
Shell<A>::Shell(const Slots& slots, bool pal) : m_slots(slots), m_pal(pal) {
    fadeStart(m_fade, 2, kFadeLength(pal));
    m_status = {1, 0};
    m_dialog.open(0);
}

template <class A>
bool Shell<A>::inputOpen(const ShellInput& in) const {
    return m_leave == 0 && in.discState == 0 && !m_dialog.active();
}

template <class A>
ShellOutput Shell<A>::step(const ShellInput& in) {
    ShellOutput out;
    if (m_spdifPending) {
        m_spdifPending = false;
        out.sounds.push_back({kSpdifRemoteId, 1, kSpdifRemoteA2, kPlaceholderA3});
    }
    if (inputOpen(in) && in.rootCircleReady && (in.padEdge & browserpad::Circle)) {
        fadeStart(m_fade, 3, kFadeLength(m_pal));
        m_dest = kDestinationClock;
        m_exec = kExecuteNone;
        m_leave = 1;
        out.requested = true;
    }
    if (m_dialog.active()) {
        if (m_leave != 0 || in.discState != 0) {
            m_dialog.cut();
        } else {
            m_dialog.step(m_pal, in.padEdge);
            if (m_dialog.kind() == 0) m_status.dvd = 1;
            else if (m_dialog.kind() == 1) m_status.hdd = 1;
        }
    }
    if (m_fade.state != 0) out.fadeAlpha = fadeStep(m_fade);
    if (m_leave != 0) {
        const int32_t old = m_leave;
        m_leave = old + 1;
        if (old >= kLeaveLimit(m_pal) && !in.ioBusy) {
            out.leave = true;
            out.destModule = m_dest;
            out.previousModule = kPreviousBrowser;
        }
    }
    return out;
}

void rootSounds(const RootSoundInput& s, std::vector<SoundCommand>& out) {
    if (s.w820 != 0) return;
    if (s.fadeIn != kPageFadeIn(s.pal)) return;
    if (s.b678 == 1 || s.w858 != 0 || s.w85c != 0) return;
    if (s.b771 != 0 && has(s.edge, browserpad::Circle)) {
        if (s.pageKind == 0) return;
        if (has(static_cast<uint32_t>(s.pageFlags), 4)) return;
        if (s.poppedKind != 0xA) browserSend(out, 0xA);
        return;
    }
    const bool triangle = s.b773 != 0 && has(s.edge, browserpad::Triangle);
    if (triangle && s.w6d0 == 2) return;
    if (s.count == 0 || s.w600 == 0 || s.w604 != 0) return;
    if (has(s.repeat, browserpad::Left)) {
        if (s.moveLeft != 0) browserSend(out, 6);
        return;
    }
    if (has(s.repeat, browserpad::Right)) {
        if (s.moveRight != 0) browserSend(out, 6);
        return;
    }
    if (has(s.repeat, browserpad::Up)) {
        if (s.moveUp != 0) browserSend(out, 6);
        return;
    }
    if (has(s.repeat, browserpad::Down)) {
        if (s.moveDown != 0) browserSend(out, 6);
        return;
    }
    if ((s.held & kHeldStops) != 0) return;
    if (s.b772 != 0 && has(s.edge, browserpad::Cross)) {
        if (!has(s.item90, 2) || !s.pred || s.itemB0 == 0) return;
        browserSend(out, 7);
        browserSend(out, 8, true);
        return;
    }
    if (triangle) {
        const bool sound = s.itemB0 == 0 || s.item690 == 1 || (s.item90 & kTriangleItemBits) != 0 || s.itemB0 == 0xE;
        if (sound) browserSend(out, 4);
    }
}

#ifndef SCENE_NATIVE_ONLY
template class Shell<EeArithmetic>;
#endif
template class Shell<NativeArithmetic>;

}
