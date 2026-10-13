#include "Scene/browser/Dialog.hpp"

#include <algorithm>

namespace scene::browser {

void ErrorDialog::open(int32_t kind) {
    if (m_count <= 0) {
        m_kind = kind;
        m_direction = 1;
        m_count = 1;
    }
}

void ErrorDialog::cut() {
    m_count = 0;
    m_direction = -1;
}

bool ErrorDialog::step(bool pal, uint32_t padEdge) {
    if (m_count == 0) return false;
    const int32_t length = dialogLength(pal);
    m_count = std::clamp(m_count + m_direction, 0, length);
    if (m_count == length && (padEdge & browserpad::Circle)) m_direction = -1;
    return true;
}

FormatStep FormatDialog::step(uint32_t padEdge, std::vector<SoundCommand>& sounds) {
    FormatStep out;
    if (!m_open) return out;
    if (m_state == 1) {
        m_answer = 0;
        m_state = 2;
    }
    if ((padEdge & browserpad::Left) && m_answer == 0) {
        browserSend(sounds, 6);
        m_answer = 1;
    }
    if ((padEdge & browserpad::Right) && m_answer == 1) {
        browserSend(sounds, 6);
        m_answer = 0;
    }
    if (padEdge & browserpad::Cross) {
        browserSend(sounds, 4);
        out.closed = true;
        out.yes = m_answer == 1;
    } else if (padEdge & browserpad::Circle) {
        browserSend(sounds, 0xA);
        out.closed = true;
    }
    if (out.closed) m_open = false;
    return out;
}

}
