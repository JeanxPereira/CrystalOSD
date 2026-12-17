#pragma once
#include <chrono>
#include <cstdint>

#include "Scene/Clock/Clock.hpp"
#include "Scene/Clock/ClockDate.hpp"
#include "Scene/Clock/ConsoleClock.hpp"

namespace app {

struct ConsoleNow {
    scene::DateWords rtc, local;
    float milliseconds;
};

int64_t utcSeconds(std::chrono::system_clock::time_point now);
ConsoleNow consoleNow(std::chrono::system_clock::time_point now, const scene::ConsoleSettings& settings);
// The OSD's time keeper gives hours, minutes, seconds and the milliseconds into the second; here the console's local time.
scene::ClockTime clockTime(std::chrono::system_clock::time_point now, const scene::ConsoleSettings& settings);
// Configuration items 6 to 0xB, which the clock screen's text formats: the local date and time.
scene::ClockItems clockItems(std::chrono::system_clock::time_point now, const scene::ConsoleSettings& settings);

}
