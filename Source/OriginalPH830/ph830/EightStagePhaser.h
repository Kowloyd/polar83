#pragma once
#include "Calibration.h"
#include "Saturation.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ph830 {

/** Eight op-amp all-pass stages, H(s) = (s - w) / (s + w) each, inside the resonance loop.

    Each stage is a trapezoidal one-pole, y = (1 - 2G) x - 2 (1 - G) s. Eight stages collapse
    to Y = A X + B, so the loop can be solved exactly within the current sample; no unit
    delay is inserted in the feedback path and the resonant peaks stay in tune.

    Polarity: IC201 inverts twice, so feedback is positive at DC and HF. Its loop gain is
    below 0.712 and |A| < 1, therefore the denominator is always positive. */
class EightStagePhaser {
public:
    using Coeffs = std::array<double, cal::kStages>;

    void prepare(double sampleRate) noexcept {
        fs_ = sampleRate;
        Gh_ = toG(cal::kWetHpHz);
        Gl_ = toG(cal::kFeedbackLpHz);
        reset();
    }

    void reset() noexcept { s_.fill(0.0); sHp_ = sLp_ = 0.0; }

    /** Converts a corner frequency to the integrator coefficient G = g / (1 + g). */
    double toG(double hz) const noexcept {
        const double g = std::tan(cal::kPi * std::min(hz, 0.45 * fs_) / fs_);
        return g / (1.0 + g);
    }

    void snapControls(const Coeffs& G, double loopGain) noexcept {
        G_ = G; res_ = loopGain; dG_.fill(0.0); dRes_ = 0.0;
    }

    /** Glides linearly to new values during the next `samples` calls to process(). */
    void rampControls(const Coeffs& G, double loopGain, int samples) noexcept {
        const double inv = 1.0 / samples;
        for (std::size_t i = 0; i < G_.size(); ++i) dG_[i] = (G[i] - G_[i]) * inv;
        dRes_ = (loopGain - res_) * inv;
    }

    /** Input: buffered signal. Output: the wet node after C230. */
    double process(double in) noexcept {
        double A = 1.0, B = 0.0;
        for (std::size_t i = 0; i < G_.size(); ++i) {
            G_[i] += dG_[i];
            const double a = 1.0 - 2.0 * G_[i];
            B = a * B - 2.0 * (1.0 - G_[i]) * s_[i];
            A *= a;
        }
        res_ += dRes_;

        const double k = Gl_ * res_ * (1.0 - Gh_);
        const double open = cal::kPhaserInGain * in + k * (B - sHp_) + (1.0 - Gl_) * sLp_;
        double v = opAmpLimit(open / (1.0 - k * A));

        for (std::size_t i = 0; i < G_.size(); ++i) {
            const double lp = G_[i] * v + (1.0 - G_[i]) * s_[i];
            s_[i] = 2.0 * lp - s_[i];
            v -= 2.0 * lp;
        }

        const double dc = Gh_ * v + (1.0 - Gh_) * sHp_;     // C230
        sHp_ = 2.0 * dc - sHp_;
        const double wet = v - dc;

        const double fb = Gl_ * res_ * wet + (1.0 - Gl_) * sLp_; // R250 / C221 / R249
        sLp_ = 2.0 * fb - sLp_;
        return wet;
    }

private:
    double fs_ = 48000.0, Gh_ = 0.0, Gl_ = 0.0;
    Coeffs G_ {}, dG_ {}, s_ {};
    double res_ = 0.0, dRes_ = 0.0, sHp_ = 0.0, sLp_ = 0.0;
};

} // namespace ph830
