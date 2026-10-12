#pragma once
#include <cstdint>
#include <vector>

#include "Scene/Sound.hpp"

namespace scene::browser {

namespace browserpad {
constexpr uint32_t Up = 0x1000, Down = 0x4000, Left = 0x8000, Right = 0x2000, Cross = 0x20, Circle = 0x40, Triangle = 0x10;
}

constexpr uint16_t kBrowserSound = 0x6300;

constexpr int32_t dialogLength(bool pal) { return pal ? 0x19 : 0x1E; }

inline void browserSend(std::vector<SoundCommand>& out, uint16_t a2, bool carriedA3 = false) {
    out.push_back({kBrowserSound, 1, a2, kPlaceholderA3, false, carriedA3});
}

class ErrorDialog {
public:
    void open(int32_t kind);
    void cut();
    bool step(bool pal, uint32_t padEdge);
    bool active() const { return m_count != 0; }
    bool closing() const { return m_direction < 0; }
    int32_t count() const { return m_count; }
    int32_t direction() const { return m_direction; }
    int32_t kind() const { return m_kind; }

private:
    int32_t m_count = 0, m_direction = 0, m_kind = 0;
};

struct FormatStep {
    bool closed = false;
    bool yes = false;
};

class FormatDialog {
public:
    void open() { m_open = true; m_state = 1; m_answer = 0; }
    bool isOpen() const { return m_open; }
    int32_t state() const { return m_state; }
    int32_t answer() const { return m_answer; }
    FormatStep step(uint32_t padEdge, std::vector<SoundCommand>& sounds);

private:
    bool m_open = false;
    int32_t m_state = 0, m_answer = 0;
};

}
