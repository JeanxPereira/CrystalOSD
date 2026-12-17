#pragma once
#include <memory>

#include "Scene/Clock/Clock.hpp"
#include "Scene/Cold/ColdData.hpp"
#include "Scene/Cold/ColdTypes.hpp"
#include "Scene/Text/Font.hpp"
#include "Scene/Text/TextData.hpp"
#include "Scene/Program/ProgramImage.hpp"
#include "Scene/Clock/Rods.hpp"

namespace scene {

struct ColdAssets {
    std::shared_ptr<const ProgramImage> program;
    std::shared_ptr<const cold::ColdData> data;
    std::shared_ptr<const TextData> text;
    std::shared_ptr<const Font> font;
    RodMesh mesh;
    RodMesh cubeMesh;
};

struct ColdStartOut {
    ClockInputs clock;
    FrameInputs frame;
};

ColdStartOut coldStart(const ColdAssets& assets, const ColdInputs& inputs);

inline void fillTime(FrameInputs& frame) { frame.timeFilled = 1; }


}
