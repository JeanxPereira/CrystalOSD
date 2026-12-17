#include "Scene/Program/ProgramData.hpp"

#include "Scene/Program/Loaders.hpp"

namespace scene {

std::shared_ptr<const ProgramData> loadProgramData(const ProgramImage& program) {
    auto data = std::make_shared<ProgramData>();
    data->cold = loadColdData(program);
    data->browser = loadBrowserData(program);
    data->opening = loadOpeningData(program);
    return data;
}

}
