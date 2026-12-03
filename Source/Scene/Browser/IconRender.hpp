#pragma once
#include <cstdint>

#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Browser/IconSlots.hpp"
#include "Scene/Browser/IconVu.hpp"
#include "Scene/Frame.hpp"

namespace scene::browser {

struct IconDrawCall {
    Mat4 world = Matrix<EeArithmetic>::identity();
    Mat4 vp = Matrix<EeArithmetic>::identity();
    int32_t counter = 0;
    int32_t stamp = 0;
    IconLights lights;
};

template <class A>
class IconRenderer {
public:
    IconSlots& slots() { return m_slots; }
    const IconSlots& slots() const { return m_slots; }
    bool draw(Frame& frame, int32_t slot, const IconDrawCall& call);

private:
    IconSlots m_slots;
    IconVu<A> m_vu;
    IconGsState m_gs;
};

extern template class IconRenderer<EeArithmetic>;
extern template class IconRenderer<NativeArithmetic>;

}
