#pragma once
#include "Calibration.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ph830 {

/** Four LEDs, each lighting a matched pair of LDRs (PH201..PH204).
    Runs at control rate and outputs the eight all-pass corner frequencies. */
class LDRModel {
public:
    void prepare(double controlRate) noexcept { dt_ = 1.0 / controlRate; }

    /** seed selects a fixed, repeatable set of component deviations. */
    void setSeed(unsigned seed) noexcept {
        unsigned s = seed * 2654435761u + 12345u;
        auto next = [&s]() noexcept {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return static_cast<double>(s) / 4294967295.0 * 2.0 - 1.0;
        };
        for (auto& v : ledDev_)  v = next();
        for (auto& v : cellDev_) v = next();
    }

    /** amount 0 = ideally trimmed unit, 1 = up to about +/-8 % (LED) and +/-4 % (cell). */
    void setTolerance(double amount) noexcept { tolerance_ = amount; }

    void snap(double u) noexcept {
        const double g = cal::ldrConductance(u);
        for (int i = 0; i < cal::kLedPairs; ++i) g_[idx(i)] = g * ledFactor(i);
    }

    /** u: control position in pot-travel units relative to 1 kHz. */
    void advance(double u) noexcept {
        const double target = cal::ldrConductance(u);
        const double ref = cal::refConductance();
        for (int i = 0; i < cal::kLedPairs; ++i) {
            double& g = g_[idx(i)];
            const double t = target * ledFactor(i);
            double tau = cal::kLdrTauRise;
            if (t < g) {
                // Darkening is slower, and slower still at low light levels.
                const double slow = std::pow(ref / std::max(g, 1.0e-3 * ref), 0.25);
                tau = cal::kLdrTauFall * std::clamp(slow, 0.5, 4.0);
            }
            g += (t - g) * (1.0 - std::exp(-dt_ / tau));
        }
    }

    double cornerHz(int stage) const noexcept {
        const double cell = 1.0 + 0.04 * tolerance_ * cellDev_[idx(stage)];
        return cal::cornerHz(g_[idx(stage / 2)] * cell);
    }

private:
    static constexpr std::size_t idx(int i) noexcept { return static_cast<std::size_t>(i); }
    double ledFactor(int i) const noexcept { return 1.0 + 0.08 * tolerance_ * ledDev_[idx(i)]; }

    double dt_ = 1.0 / 6000.0, tolerance_ = 0.0;
    std::array<double, cal::kLedPairs> g_ {}, ledDev_ {};
    std::array<double, cal::kStages> cellDev_ {};
};

} // namespace ph830
