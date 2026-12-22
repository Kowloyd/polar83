#pragma once
#include "Calibration.h"
#include "Parameters.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ph830 {

/** Integrator + Schmitt trigger oscillator (IC7 / IC8a) and its two wave shapers.

    The state is one phase value: 0..0.5 is the rising half of the triangle, 0.5..1 the
    falling half. Sine and saw are derived from the triangle and the comparator state,
    exactly as in the circuit, so all waveforms share one period. Outputs: +/-1 = +/-5 V. */
class Lfo {
public:
    Lfo() { buildSineTable(); }

    void prepare(double controlRate) noexcept {
        dt_ = 1.0 / controlRate;
        kSine_ = 1.0 - std::exp(-2.0 * cal::kPi * cal::kSineLpHz * dt_);
        kSaw_  = 1.0 - std::exp(-2.0 * cal::kPi * cal::kSawLpHz * dt_);
        kTrig_ = std::exp(-dt_ / cal::kTrigTau);
    }

    void reset(double phase = 0.25) noexcept {
        phase_ = wrap(phase); residual_ = 0.0; primed_ = false;
    }
    void setPhase(double phase) noexcept { phase_ = wrap(phase); residual_ = 0.0; }
    double phase() const noexcept { return phase_; }

    /** Original: Q18 shorts the integrating capacitor. The triangle returns to 0 V and goes
        on in the direction it already had, because the comparator is not reset. */
    void trigger(TriggerMode mode) noexcept {
        const double before = triangle(phase_) + residual_;
        if (mode == TriggerMode::Original) phase_ = phase_ < 0.5 ? 0.25 : 0.75;
        else                               phase_ = 0.0;
        residual_ = before - triangle(phase_);
    }

    void advance(double hz) noexcept {
        phase_ = wrap(phase_ + hz * dt_);
        residual_ *= kTrig_;
    }

    /** Value for one channel (0 or 1) at an additional phase offset, in cycles. */
    double output(int channel, double offset, Waveform w, ExtraWave extra) noexcept {
        const double p = wrap(phase_ + offset);
        const double raw = shape(p, residual_, w, extra);
        double& lp = lp_[static_cast<std::size_t>(channel)];
        if (!primed_) { lp_.fill(raw); primed_ = true; }

        if (extra == ExtraWave::PureSine) { lp = raw; return raw; }
        const bool sine = extra == ExtraWave::Off && w == Waveform::Sine;
        const bool tri  = extra == ExtraWave::Off && w == Waveform::Triangle;
        lp += (sine ? kSine_ : kSaw_) * (raw - lp);
        if (tri)  return raw;
        if (sine) return raw / 11.0 + lp * 10.0 / 11.0;  // non-inverting amp, 1 + 100k||C44 / 10k
        return lp;
    }

    /** Static waveform without the smoothing capacitors; also used by the GUI. */
    double shape(double p, double residual, Waveform w, ExtraWave extra) const noexcept {
        switch (extra) {
            case ExtraWave::PureSine:   return -std::cos(2.0 * cal::kPi * p);
            case ExtraWave::FallingSaw: return 1.0 - 2.0 * p;
            case ExtraWave::Square:     return p < 0.5 ? 1.0 : -1.0;
            case ExtraWave::Off:        break;
        }
        const double x = std::clamp(triangle(p) + residual, -1.0, 1.0);
        if (w == Waveform::Triangle) return x;
        if (w == Waveform::Sine)     return sineFromTriangle(x);
        return p < 0.5 ? 0.5 * (x - 1.0) : 0.5 * (1.0 - x); // Q21 flips the gain of IC9
    }

    static double triangle(double p) noexcept { return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p; }
    static double wrap(double p) noexcept { p -= std::floor(p); return p >= 1.0 ? 0.0 : p; }

    double sineFromTriangle(double x) const noexcept {
        const double a = std::min(std::abs(x), 1.0) * (kTable - 1);
        const int i = std::min(static_cast<int>(a), kTable - 2);
        const double f = a - i;
        const double y = table_[static_cast<std::size_t>(i)] * (1.0 - f)
                       + table_[static_cast<std::size_t>(i + 1)] * f;
        return x < 0.0 ? -y : y;
    }

private:
    static constexpr int kTable = 513;

    /** Solves the diode clipper R141 (10k), R142, D7, D8 driven by the 5 V triangle.
        R142 reads as 1.5k [B]; diode constants are typical for the 1S1588 class [B]. */
    void buildSineTable() noexcept {
        constexpr double r1 = 10.0e3, r2 = 1.5e3, is = 2.5e-9, nvt = 1.75 * 0.02585;
        for (int i = 0; i < kTable; ++i) {
            const double v = cal::kLfoVolts * i / (kTable - 1);
            double lo = 0.0, hi = v;
            for (int n = 0; n < 60; ++n) {
                const double y = 0.5 * (lo + hi);
                const double net = (v - y) / r1 - y / r2 - 2.0 * is * std::sinh(y / nvt);
                (net > 0.0 ? lo : hi) = y;
            }
            table_[static_cast<std::size_t>(i)] = 0.5 * (lo + hi);
        }
        const double peak = table_.back();
        for (auto& y : table_) y /= peak;
    }

    double dt_ = 1.0 / 6000.0, kSine_ = 1.0, kSaw_ = 1.0, kTrig_ = 0.0;
    double phase_ = 0.25, residual_ = 0.0;
    bool primed_ = false;
    std::array<double, 2> lp_ {};
    std::array<double, static_cast<std::size_t>(kTable)> table_ {};
};

} // namespace ph830
