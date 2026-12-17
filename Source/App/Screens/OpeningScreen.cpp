#include "App/Screens/OpeningScreen.hpp"

namespace app {

OpeningScreen::OpeningScreen(const scene::opening::BootOptions& options, const scene::opening::OpeningData& data) : m_opening(options, data) {}

void OpeningScreen::step() {
    m_frame = m_opening.frame();
}

}
