#pragma once

#include <cstdint>
#include <string>

namespace wc {

// Local-time breakdown of a UTC instant in one zone.
struct ZoneTime {
    int year = 0;
    int month = 0;   // 1-12
    int day = 0;     // 1-31
    int hour = 0;    // 0-23
    int minute = 0;  // 0-59
    int second = 0;
    int wday = 0;    // 0=Sunday .. 6=Saturday (tm_wday)
    bool isDst = false;
};

// Converts a UTC epoch to a zone's local time using a POSIX TZ string
// (plan §5.1). Pure logic: no hardware or RTOS dependency, so it is
// host-testable (env:native) and identical on target.
//
// Fixed-offset zones (no DST rule, e.g. "IST-5:30") convert arithmetically
// via gmtime_r and never touch the process TZ environment — stateless, safe
// to call concurrently. Zones with DST rules use the libc TZ mechanism; the
// TZ env is only rewritten when the active zone changes (see .cpp for the
// setenv-leak rationale), guarded by a mutex, so concurrent use across the
// render loop and the web-server task is safe.
class TimezoneService {
public:
    explicit TimezoneService(std::string posixTz);

    ZoneTime toZone(std::int64_t utcEpoch) const;

    static std::string istPosixTz();  // Asia/Kolkata: fixed UTC+05:30
    static std::string etPosixTz();   // America/New_York: US DST since 2007

private:
    std::string posixTz_;
    bool useFixedOffset_ = false;  // true: arithmetic path (no TZ env)
    long fixedOffsetSecs_ = 0;     // UTC offset, east-positive (fixed path)
};

}  // namespace wc
