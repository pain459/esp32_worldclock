#pragma once

#include <cstdint>

namespace wc {

// The eight world-market clocks assigned to buttons S1..S8 (plan-revised:
// world-clock mode). Index 0..7 == button S1..S8 == market number 1..8.
//
// Each entry carries:
//   name   - human label (logs / future UI; not rendered on the 7-seg display)
//   iana   - IANA zone name, used ONLY to validate the POSIX string on host
//   posix  - POSIX TZ string consumed by TimezoneService on the target
//            (POSIX sign convention: offset is west-positive, so UTC+X -> -X)
struct MarketInfo {
    const char* name;
    const char* iana;
    const char* posix;
};

// Ordered "follow the sun": earliest market open -> latest close.
constexpr MarketInfo kMarkets[8] = {
    {"Sydney",    "Australia/Sydney",  "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Tokyo",     "Asia/Tokyo",        "JST-9"},
    {"Hong Kong", "Asia/Hong_Kong",    "HKT-8"},
    {"Singapore", "Asia/Singapore",    "SGT-8"},
    {"Dubai",     "Asia/Dubai",        "GST-4"},
    {"London",    "Europe/London",     "GMT0BST,M3.5.0/1,M10.5.0/2"},
    {"Frankfurt", "Europe/Berlin",     "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"New York",  "America/New_York",  "EST5EDT,M3.2.0,M11.1.0"},
};

constexpr int kMarketCount = 8;

}  // namespace wc