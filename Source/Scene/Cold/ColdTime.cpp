#include "Scene/Cold/ColdTime.hpp"

#include <stdexcept>

#include "Scene/Math/Numeric.hpp"
#include "Scene/Clock/ClockDate.hpp"

namespace scene {

namespace {

constexpr int32_t kBaseCity = 0x33;

int32_t baseZone(const cold::TimeData& data) {
    for (const cold::ZoneRow& row : data.zones)
        if (row.city == kBaseCity) return row.offset;
    throw std::runtime_error("no time zone entry for the base city");
}

}

ColdTimeOut coldTime(const cold::TimeData& data, const RtcTime& rtc, int timeZone, bool summer, bool pal) {
    const int64_t minutes = (summer ? 60 : 0) + static_cast<int64_t>(timeZone) - baseZone(data);
    const int64_t seconds = secondsOf(rtc.year, rtc.month, rtc.day, rtc.hour, rtc.minute, rtc.second) + minutes * 60;
    const std::array<int32_t, 6> date = dateOf(seconds);
    ColdTimeOut out;
    out.year = date[0];
    out.month = date[1];
    out.day = date[2];
    out.time.hours = date[3];
    out.time.minutes = date[4];
    out.time.seconds = date[5];
    out.time.milliseconds = 0;
    out.timeFilled = false;
    out.zone[0] = timeZone;
    out.zone[1] = summer ? 1 : 0;
    const float rate = pal ? 50.0f : data.frameRateNtsc;
    out.framePeriod = 1000.0f / rate;
    return out;
}


}
