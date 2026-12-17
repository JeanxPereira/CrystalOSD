#include "App/ConsoleTime.hpp"

namespace app {

using std::chrono::system_clock;

int64_t utcSeconds(system_clock::time_point now) { return std::chrono::floor<std::chrono::seconds>(now).time_since_epoch().count(); }

ConsoleNow consoleNow(system_clock::time_point now, uint32_t zoneWord) {
    const auto second = std::chrono::floor<std::chrono::seconds>(now);
    const scene::DateWords rtc = scene::rtcAt(second.time_since_epoch().count());
    return {rtc, scene::localOf(rtc, scene::zoneOf(zoneWord)), std::chrono::duration<float, std::milli>(now - second).count()};
}

scene::ClockTime clockTime(system_clock::time_point now, uint32_t zoneWord) {
    const ConsoleNow c = consoleNow(now, zoneWord);
    return {c.milliseconds, c.local[5], c.local[4], c.local[3]};
}

scene::ClockItems clockItems(system_clock::time_point now, uint32_t zoneWord) {
    const scene::DateWords l = consoleNow(now, zoneWord).local;
    return {l[0], l[1], l[2], l[3], l[4], l[5]};
}

}
