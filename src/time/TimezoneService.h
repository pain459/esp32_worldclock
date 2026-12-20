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
// Note: conversion applies the zone's TZ via setenv/tzset on each call,
// so instances must not be used concurrently from multiple tasks.
class TimezoneService {
public:
    explicit TimezoneService(std::string posixTz);

    ZoneTime toZone(std::int64_t utcEpoch) const;

    static std::string istPosixTz();  // Asia/Kolkata: fixed UTC+05:30
    static std::string etPosixTz();   // America/New_York: US DST since 2007

private:
    std::string posixTz_;
};

}  // namespace wc
