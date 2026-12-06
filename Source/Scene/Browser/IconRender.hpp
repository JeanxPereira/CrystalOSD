#pragma once
#include <cstdint>

#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Browser/IconSlots.hpp"
#include "Scene/Browser/IconVu.hpp"
#include "Scene/Frame.hpp"

namespace scene::browser {

struct IconDrawCall {
    Mat4 world = Matrix::identity();
    Mat4 vp = Matrix::identity();
    int32_t counter = 0;
    int32_t stamp = 0;
    IconLights lights;
};

class IconRenderer {
public:
    IconSlots& slots() { return m_slots; }
    const IconSlots& slots() const { return m_slots; }
    bool draw(Frame& frame, int32_t slot, const IconDrawCall& call);

private:
    IconSlots m_slots;
    IconVu m_vu;
    IconGsState m_gs;
};


}
