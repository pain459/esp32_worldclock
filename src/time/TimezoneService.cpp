#include "time/TimezoneService.h"

#include <cstdlib>
#include <ctime>

namespace wc {

TimezoneService::TimezoneService(std::string posixTz) : posixTz_(std::move(posixTz)) {}

ZoneTime TimezoneService::toZone(std::int64_t utcEpoch) const {
    const std::time_t t = static_cast<std::time_t>(utcEpoch);
    ::setenv("TZ", posixTz_.c_str(), 1);
    ::tzset();
    std::tm tm{};
    if (::localtime_r(&t, &tm) == nullptr) {
        return {};  // safe zero default on failure
    }
    ZoneTime z;
    z.year = tm.tm_year + 1900;
    z.month = tm.tm_mon + 1;
    z.day = tm.tm_mday;
    z.hour = tm.tm_hour;
    z.minute = tm.tm_min;
    z.second = tm.tm_sec;
    z.wday = tm.tm_wday;
    z.isDst = tm.tm_isdst > 0;
    return z;
}

std::string TimezoneService::istPosixTz() {
    return "IST-5:30";  // POSIX sign convention: UTC+05:30 -> -5:30
}

std::string TimezoneService::etPosixTz() {
    // US DST: 2nd Sunday of March 02:00 -> EDT, 1st Sunday of November 02:00 -> EST
    return "EST5EDT,M3.2.0,M11.1.0";
}

}  // namespace wc
