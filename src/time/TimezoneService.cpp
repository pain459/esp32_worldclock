#include "time/TimezoneService.h"

#include <cstdlib>
#include <ctime>
#include <mutex>

namespace wc {

namespace {

// Global TZ environment for zones that use the libc TZ mechanism (DST rules).
//
// Why this is careful code: picolibc's setenv() — and putenv(), which calls it
// — allocates a new env entry on every call and leaks the overwritten one
// (~15 B/call). The render loop runs at 5 Hz with two zones interleaved (IST +
// market), so a per-call setenv drained ~210 B/s of heap and reset the device
// every ~21 min (soak test, 2026-12-23). Two mitigations:
//   1. Fixed-offset zones convert arithmetically (gmtime_r) and never touch TZ.
//   2. DST zones call setenv only when the active zone changes (getenv check);
//      tzset() itself does not allocate. The mutex serialises the TZ-env write
//      plus localtime_r across the render loop and the web-server task.
std::mutex gTzMtx;

// Parse a fixed-offset POSIX TZ ("IST-5:30", "JST-9"). Returns false for zones
// with DST rules (a comma) or no explicit sign; callers then fall back to the
// TZ mechanism, which is always correct. `offsetSecs` is the UTC offset,
// east-positive (IST-5:30 -> +19800).
bool parseFixedOffset(const std::string& tz, long& offsetSecs) {
    if (tz.find(',') != std::string::npos) {
        return false;  // DST transition rules present
    }
    std::size_t i = 3;  // POSIX TZ name is >= 3 chars; the offset follows it.
    while (i < tz.size() && tz[i] != '+' && tz[i] != '-') {
        ++i;
    }
    if (i >= tz.size()) {
        return false;  // no offset sign found
    }
    // POSIX sign convention: the offset is west-positive, so '+' means west of
    // Greenwich (negative UTC) and '-' means east (positive UTC).
    const bool west = (tz[i] == '+');
    ++i;
    auto readNum = [&]() -> long {
        long v = 0;
        bool any = false;
        while (i < tz.size() && tz[i] >= '0' && tz[i] <= '9') {
            v = v * 10 + (tz[i] - '0');
            ++i;
            any = true;
        }
        return any ? v : -1;
    };
    const long hh = readNum();
    if (hh < 0) {
        return false;
    }
    long mm = 0;
    long ss = 0;
    if (i < tz.size() && tz[i] == ':') {
        ++i;
        mm = readNum();
        if (mm < 0) {
            mm = 0;
        }
        if (i < tz.size() && tz[i] == ':') {
            ++i;
            ss = readNum();
            if (ss < 0) {
                ss = 0;
            }
        }
    }
    const long total = hh * 3600 + mm * 60 + ss;
    offsetSecs = west ? -total : total;
    return true;
}

}  // namespace

TimezoneService::TimezoneService(std::string posixTz)
    : posixTz_(std::move(posixTz)) {
    useFixedOffset_ = parseFixedOffset(posixTz_, fixedOffsetSecs_);
}

ZoneTime TimezoneService::toZone(std::int64_t utcEpoch) const {
    std::tm tm{};
    if (useFixedOffset_) {
        // Arithmetic path: shift the epoch by the fixed UTC offset and break
        // it down as UTC. No global state, no TZ env, no allocation.
        const std::time_t t = static_cast<std::time_t>(utcEpoch + fixedOffsetSecs_);
        if (::gmtime_r(&t, &tm) == nullptr) {
            return {};
        }
    } else {
        // TZ-mechanism path (DST zones). setenv only when the active zone
        // changes; tzset() does not allocate, so steady state is leak-free.
        const std::time_t t = static_cast<std::time_t>(utcEpoch);
        std::lock_guard<std::mutex> lock(gTzMtx);
        const char* cur = ::getenv("TZ");
        if (cur == nullptr || posixTz_ != cur) {
            ::setenv("TZ", posixTz_.c_str(), 1);
            ::tzset();
        }
        if (::localtime_r(&t, &tm) == nullptr) {
            return {};
        }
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