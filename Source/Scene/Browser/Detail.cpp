#include "Scene/Browser/Detail.hpp"

#include <cstdio>

#include "Scene/Clock/ClockDate.hpp"

namespace scene::browser {

namespace {

constexpr const char* kDateNone = "\ap@0----\ap00/\ap@0--\ap00/\ap@0--\ap00";
constexpr const char* kYearFirst = "%04d/%02d/%02d";
constexpr const char* kDateNoneOther = "\ap@0--\ap00/\ap@0--\ap00/\ap@0----\ap00";
constexpr const char* kYearLast = "%02d/%02d/%04d";
constexpr const char* kTimeNone24 = "\ap@0--\ap00:\ap@0--\ap00:\ap@0--\ap00";
constexpr const char* kTime24 = "\ap@0%2d\ap00:%02d:%02d";
constexpr const char* kTimeNone12 = "\ap@0--\ap00:\ap@0--\ap00:\ap@0--\ap00 \ar0.80\ap@A-\ap@M-\ap00\ar0.00";
constexpr const char* kTime12 = "\ap@0%2d\ap00:%02d:%02d %s";
constexpr const char* kMorning = "\ar0.80\ap@AA\ap00M\ar0.00";
constexpr const char* kAfternoon = "\ar0.80\ap@AP\ap00M\ar0.00";
constexpr const char* kSeparator = " ";

constexpr int32_t kNoDeviceIndex = 264;
constexpr int32_t kFlagLocked = 0x80;
constexpr int32_t kFlagOtherRoute = 0x10000;
constexpr int32_t kTimer = 30;
constexpr int32_t kTimerPal = 25;
constexpr int32_t kFixedTransparency = 115;

template <class... Args>
std::string print(const char* format, Args... args) {
    char out[96];
    std::snprintf(out, sizeof out, format, args...);
    return out;
}

bool dated(int32_t kind) { return kind >= 14 && kind <= 18; }

int32_t deviceIndex(int32_t device) { return device < 2 ? kNoDeviceIndex : device < 12 ? device - 2 : device - 4; }

}

// HDD OSD 0x214550: the date in the order the date format names; a format outside 0..2 gives no string.
std::string formatDate(int32_t year, int32_t month, int32_t day, int32_t format) {
    if (format == 0) return year < 0 ? kDateNone : print(kYearFirst, year, month, day);
    if (format == 1) return year < 0 ? kDateNoneOther : print(kYearLast, month, day, year);
    if (format == 2) return year < 0 ? kDateNoneOther : print(kYearLast, day, month, year);
    return {};
}

// HDD OSD 0x214640: 24-hour time, or 12-hour with the hour % 12 (12 for 0) and the morning or afternoon mark.
std::string formatTime(int32_t hour, int32_t minute, int32_t second, int32_t format) {
    if (format == 0) return hour < 0 ? kTimeNone24 : print(kTime24, hour, minute, second);
    if (format == 1) return hour < 0 ? kTimeNone12 : print(kTime12, hour % 12 != 0 ? hour % 12 : 12, minute, second, hour < 12 ? kMorning : kAfternoon);
    return {};
}

// HDD OSD 0x2425E8 into 0x471B30: the modify date moved from the base zone to the configured one, date, space, time.
std::string detailDate(const SaveRecord& record, const DetailSettings& settings) {
    if (!dated(record.kind)) return {};
    const int32_t index = deviceIndex(settings.device);
    const int32_t dateFormat = (settings.dateWord & 3) < 3 ? static_cast<int32_t>(settings.dateWord & 3) : 0;
    const int32_t timeFormat = static_cast<int32_t>((settings.settingsWord >> 30) & 1);
    int32_t y = -1, mo = 0, d = 0, h = -1, mi = 0, s = 0;
    if (index >= 8 || settings.deviceType == 2 || settings.deviceType == 6) {
        const SaveStamp& t = record.entry.modified;
        const auto local = dateOf(zoned(secondsOf(t.year, t.month, t.day, t.hour, t.min, t.sec), settings.settingsWord));
        y = local[0], mo = local[1], d = local[2], h = local[3], mi = local[4], s = local[5];
    }
    return formatDate(y, mo, d, dateFormat) + kSeparator + formatTime(h, mi, s, timeFormat);
}

// HDD OSD 0x254778 and 0x2425E8 for Triangle on a record (mode 0): what the detail page opens with.
std::optional<DetailPage> openDetail(const SaveRecord& record, const DetailSettings& settings) {
    const int32_t kind = record.kind;
    if (!record.modelled || kind == 0 || kind == 1 || kind == 12 || kind == 14 || (record.flags & kFlagOtherRoute) != 0) return std::nullopt;
    DetailPage page;
    page.kind = kind;
    page.flags = record.flags;
    page.group = record.group;
    page.length = record.length;
    page.size = record.sizeKb;
    page.lineBreak = record.lineBreak > 48 ? 48 : record.lineBreak;
    page.title = record.title;
    page.date = detailDate(record, settings);
    if (record.picture == -1 && (kind == 17 || kind == 15)) {
        page.colours = record.background;
        page.transparency = record.transparency;
    } else {
        for (size_t i = 0; i < page.colours.size(); i += 4) {
            page.colours[i] = 20;
            page.colours[i + 1] = 20;
            page.colours[i + 2] = 60;
        }
        page.transparency = kFixedTransparency;
        page.fixedColours = true;
    }
    page.options = {0, 6, 7, 1, 2};
    const int32_t shown = (record.flags & kFlagLocked) != 0 ? 0 : 1;
    page.enabled[0] = shown;
    page.enabled[6] = shown;
    page.enabled[1] = 1;
    page.enabled[7] = (kind < 17 || kind > 18) && (settings.device < 2 || settings.device > 9) && kind != 16 ? 1 : 0;
    page.timers.assign(page.options.size(), settings.pal ? kTimerPal : kTimer);
    return page;
}

}
