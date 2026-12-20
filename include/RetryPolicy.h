#pragma once

#include <cstdint>

// Shared retry/backoff schedule (plan §5.1, §5.2):
// 1 min -> 5 min -> 15 min -> hourly cap. Pure logic, host-testable.
namespace wc {

inline std::uint32_t backoffDelaySec(std::uint32_t attempt) {
    switch (attempt) {
        case 0:  return 60;
        case 1:  return 300;
        case 2:  return 900;
        default: return 3600;
    }
}

}  // namespace wc
