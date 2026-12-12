// Adaptive per-frame budget. Keeps each slice of work close to a time target on any device.
#pragma once

#include <algorithm>
#include <cstdint>

namespace tj {

// Pure function so it can be tested. `done` work units took `elapsedMs`; aim for `targetMs`.
[[nodiscard]] inline uint32_t adaptBudget(uint32_t current, uint32_t done, double elapsedMs,
                                          double targetMs, uint32_t minUnits = 8,
                                          uint32_t maxUnits = 4096) {
    if (done == 0 || elapsedMs <= 1e-6 || targetMs <= 0.0) return current;
    const double perMs = static_cast<double>(done) / elapsedMs;
    const auto next = static_cast<uint32_t>(perMs * targetMs);
    return std::clamp(next, minUnits, maxUnits);
}

}  // namespace tj
