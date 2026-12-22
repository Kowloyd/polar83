#pragma once
#include "Lfo.h"
#include "Smoothing.h"
#include <array>

namespace ph830 {

/** LFO, EXT CV jacks with their normalled contacts, and the right-channel inverter (IC6a). */
class ModulationEngine {
public:
    void prepare(double controlRate) noexcept {
        lfo_.prepare(controlRate);
        for (auto& s : cvLag_) s.prepare(controlRate, 0.003);
    }
    void reset() noexcept { lfo_.reset(); for (auto& s : cvLag_) s.snap(0.0); }

    void trigger(TriggerMode m) noexcept { lfo_.trigger(m); }
    void setPhase(double p) noexcept { lfo_.setPhase(p); }
    double phase() const noexcept { return lfo_.phase(); }

    /** Advances one control tick. Result: normalised drive per channel (1 = 5 V). */
    std::array<double, 2> tick(const EngineParams& p) noexcept {
        double rate = p.rateHz;
        if (p.ext.rateRange) rate *= p.ext.rateMultiply;
        if (p.ext.tempoSync && p.hostRateHz > 0.0) rate = p.hostRateHz;
        lfo_.advance(rate);

        const double offset = p.ext.stereoPhase ? p.ext.rightPhase : 0.0;
        const double lfoL = lfo_.output(0, 0.0, p.waveform, p.ext.wave);
        const double lfoR = lfo_.output(1, offset, p.waveform, p.ext.wave);

        const double cvL = cvLag_[0].next(p.cvLeft.volts  / cal::kLfoVolts);
        const double cvB = cvLag_[1].next(p.cvBoth.volts  / cal::kLfoVolts);
        const double cvR = cvLag_[2].next(p.cvRight.volts / cal::kLfoVolts);

        const double left  = p.cvLeft.connected  ? cvL : (p.cvBoth.connected ? cvB : lfoL);
        double       right = p.cvRight.connected ? cvR : (p.cvBoth.connected ? cvB : lfoR);
        // On the hardware the inverter also acts on an external right-channel CV.
        if (p.invertRight && p.remoteInvertOn) right = -right;
        return { left, right };
    }

private:
    Lfo lfo_;
    std::array<ControlLag, 3> cvLag_ {};
};

} // namespace ph830
