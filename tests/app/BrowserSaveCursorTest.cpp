#include <string>
#include <vector>

#include "Scene/Browser/Devices.hpp"
#include "../Check.hpp"

using namespace scene::browser;

namespace {

using Grid = Devices<scene::EeArithmetic>;

DeviceSlots cardOf(int32_t saves) {
    DeviceSlots slots;
    DeviceSlot& slot = slots[0];
    slot.state = CardState::Formatted;
    slot.hasSaves = saves > 0;
    slot.listCount = saves;
    for (int32_t i = 0; i < saves; ++i) {
        SaveRecord record;
        record.modelled = true;
        record.kind = 17;
        record.flags = 0x24;
        record.title = "Save " + std::to_string(i);
        record.length = static_cast<int32_t>(record.title.size());
        slot.saves.push_back(record);
    }
    return slots;
}

int32_t moves = 0;

void step(Grid& grid, uint32_t pressed = 0, int32_t frames = 1) {
    for (int32_t i = 0; i < frames; ++i) {
        DevicesInput in;
        in.pad.pressed = i == 0 ? pressed : 0;
        in.pad.repeating = in.pad.pressed;
        const DevicesOutput out = grid.step(in);
        for (const scene::SoundCommand& sound : out.sounds)
            if (sound.a2 == 6) ++moves;
    }
}

void enterCard(Grid& grid) {
    step(grid, 0, 40);
    step(grid, browserpad::Right, 1);
    step(grid, browserpad::Cross, 1);
    step(grid, 0, 60);
}

}

int main() {
    Grid grid(cardOf(25), false);
    enterCard(grid);
    CHECK(!grid.onRoot());
    CHECK(grid.saveCursor() == 0);
    CHECK(grid.saveTitle() && grid.saveTitle()->first == "Save 0" && grid.saveTitle()->alpha == 128);

    moves = 0;
    step(grid, browserpad::Left);
    CHECK(grid.saveCursor() == 0);
    CHECK(grid.saveFocus());
    CHECK(!grid.saveTitle());
    CHECK(moves == 1);
    step(grid, browserpad::Left);
    step(grid, browserpad::Up);
    CHECK(grid.saveFocus());
    CHECK(moves == 1);
    step(grid, browserpad::Down);
    CHECK(!grid.saveFocus());
    CHECK(grid.saveCursor() == 0);
    CHECK(moves == 2);
    step(grid, browserpad::Up);
    CHECK(grid.saveFocus());
    step(grid, browserpad::Right);
    CHECK(!grid.saveFocus());
    CHECK(grid.saveCursor() == 0);
    CHECK(moves == 4);
    step(grid, browserpad::Right);
    CHECK(grid.saveCursor() == 1);
    CHECK(moves == 5);
    step(grid, browserpad::Up);
    CHECK(grid.saveCursor() == 1);
    step(grid, browserpad::Down);
    step(grid, browserpad::Down);
    step(grid, browserpad::Down);
    CHECK(grid.saveCursor() == 16);
    CHECK(grid.saveFirst() == 0);
    step(grid, browserpad::Down);
    CHECK(grid.saveCursor() == 21);
    CHECK(grid.saveFirst() == 5);
    step(grid, browserpad::Right, 15);
    CHECK(grid.saveCursor() == 21);
    step(grid, browserpad::Right);
    CHECK(grid.saveCursor() == 22);
    step(grid, browserpad::Down);
    CHECK(grid.saveCursor() == 22);
    CHECK(grid.saveFirst() == 5);
    step(grid, browserpad::Up);
    CHECK(grid.saveCursor() == 17);
    step(grid, browserpad::Up);
    CHECK(grid.saveCursor() == 12);
    step(grid, browserpad::Up);
    CHECK(grid.saveCursor() == 7);
    CHECK(grid.saveFirst() == 5);
    step(grid, browserpad::Up);
    CHECK(grid.saveCursor() == 2);
    CHECK(grid.saveFirst() == 0);
    step(grid, 0, 16);
    CHECK(grid.saveTitle()->first == "Save 2");

    step(grid, browserpad::Circle, 1);
    step(grid, 0, 60);
    CHECK(grid.onRoot());
    step(grid, browserpad::Cross, 1);
    step(grid, 0, 60);
    CHECK(grid.saveCursor() == 2);
    CHECK(grid.saveTitle()->alpha == 128);
    step(grid, browserpad::Left);
    step(grid, browserpad::Left);
    step(grid, browserpad::Left);
    CHECK(grid.saveFocus());
    step(grid, browserpad::Circle, 1);
    step(grid, 0, 60);
    CHECK(grid.onRoot());
    CHECK(!grid.saveFocus());

    Grid shortGrid(cardOf(3), false);
    enterCard(shortGrid);
    step(shortGrid, browserpad::Down);
    CHECK(shortGrid.saveCursor() == 2);
    step(shortGrid, browserpad::Down);
    CHECK(shortGrid.saveCursor() == 2);
    step(shortGrid, browserpad::Up);
    CHECK(shortGrid.saveCursor() == 0);
    return 0;
}
