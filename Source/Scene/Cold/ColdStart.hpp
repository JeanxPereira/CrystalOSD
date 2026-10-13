#pragma once
#include <memory>

#include "Scene/Clock/Clock.hpp"
#include "Scene/Cold/ColdTypes.hpp"
#include "Scene/Text/Font.hpp"
#include "Scene/Program/ProgramImage.hpp"
#include "Scene/Clock/Rods.hpp"

namespace scene {

struct ColdAssets {
    std::shared_ptr<const ProgramImage> program;
    std::shared_ptr<const Font> font;
    RodMesh mesh;
    RodMesh cubeMesh;
};

struct ColdStartOut {
    ClockInputs clock;
    FrameInputs frame;
};

template <class A>
ColdStartOut coldStart(const ColdAssets& assets, const ColdInputs& inputs);

inline void fillTime(FrameInputs& frame) { frame.timeFilled = 1; }


}
