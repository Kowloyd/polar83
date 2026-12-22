#pragma once
#include "PhaseMatrix/PhaseMatrix.h"

namespace polar {

/** Phase Configuration Freeze. When Hold is switched on, the current phase network is
    captured and runs beside the live one; Morph Amount blends between the two. The captured
    settings are plain numbers, so they are saved with presets. Audio is never captured here. */
class PhaseFreeze {
public:
    void prepare(double fs, int tick) { net_.prepare(fs, tick); mix_.prepare(fs, 0.03); reset(); }
    void reset() noexcept { net_.reset(); mix_.snap(0.0); }

    /** Restores a capture from a preset. If Hold is still off, the preset is about to switch it
        on, and that one edge must not overwrite the restored capture. */
    void restore(const MatrixSettings& s) noexcept { captured_ = s; keep_ = !held_; }
    const MatrixSettings& captured() const noexcept { return captured_; }

    /** Returns true when a new configuration was captured in this tick. */
    bool update(const Values& v, const MatrixSettings& live, bool enabled) noexcept {
        const bool hold = enabled && v.on(P::fzHold);
        const bool edge = hold && !held_, fresh = edge && !keep_;
        if (edge) keep_ = false;
        if (fresh) captured_ = live;
        if (enabled) held_ = hold;                           // leaving for Vintage mode keeps the capture
        mix_.set(hold ? v[P::fzMorph] : 0.0);
        if (active()) net_.update(modified(v));              // also while fading out: ramps need a new goal every tick
        return fresh;
    }
    bool active() const noexcept { return held_ || mix_.value() > 0.0; }

    /** in: matrix input; l/r: live network output, replaced by the blend. */
    void process(const double* inL, const double* inR, double* l, double* r, int n) noexcept {
        std::array<double, kMaxTick> fl, fr;
        std::copy(inL, inL + n, fl.begin()); std::copy(inR, inR + n, fr.begin());
        net_.process(fl.data(), fr.data(), n);
        for (int i = 0; i < n; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const double m = mix_.next();
            l[i] += m * (fl[k] - l[i]); r[i] += m * (fr[k] - r[i]);
        }
    }

private:
    MatrixSettings modified(const Values& v) const noexcept {
        MatrixSettings s = captured_;
        s.freq *= std::exp2(v[P::fzFreq]);
        s.spread += v[P::fzSpread];
        s.lineOffset += v[P::fzSpectral];                    // moves the second line of each side
        s.feedback = std::clamp(s.feedback + v[P::fzFeedback], -0.98, 0.98);
        // Resonance: 0.5 = as captured. Lower damps the loop, higher opens it and sharpens the peaks.
        const double q = 2.0 * v[P::fzReso] - 1.0;
        s.highCut = std::clamp(s.highCut * std::exp2(3.0 * q), 200.0, 18000.0);
        s.feedback = q > 0 ? s.feedback + q * 0.8 * ((s.feedback < 0 ? -0.98 : 0.98) - s.feedback) : s.feedback * (1.0 + 0.6 * q);
        s.pan = v[P::fzStereo];
        return s;
    }
    PhaseMatrix net_;
    MatrixSettings captured_;
    LinearRamp mix_;
    bool held_ = false, keep_ = false;
};

} // namespace polar
