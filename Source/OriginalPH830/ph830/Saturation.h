#pragma once
#include "Calibration.h"
#include <cmath>

namespace ph830 {

/** Op-amp output limit. Exactly linear below 85 % of the rail (the original is a
    low-distortion design), then a smooth knee that never exceeds the rail. */
inline double opAmpLimit(double x) noexcept {
    constexpr double rail = cal::kClipLevel;
    constexpr double knee = 0.85 * rail;
    constexpr double span = rail - knee;
    const double a = std::abs(x);
    if (a <= knee) return x;
    const double y = knee + span * std::tanh((a - knee) / span);
    return x < 0.0 ? -y : y;
}

} // namespace ph830
