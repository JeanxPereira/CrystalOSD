#include "App/App.hpp"
#include "App/Options.hpp"
#include "Core/Log.hpp"

int main(int argc, char** argv) {
    std::optional<app::Options> options = app::parseOptions(argc, argv);
    if (!options) return 1;
    if (!options->logFile.empty()) core::Log::get().open(options->logFile);
    app::applyOverrides(*options);
    app::App application(std::move(*options));
    return application.run();
}
