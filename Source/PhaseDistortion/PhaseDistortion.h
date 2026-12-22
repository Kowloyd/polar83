#pragma once
#include "Parameters/Params.h"
#include "ph830/Oversampler.h"

namespace polar {

/** Phase distortion by audio-rate all-pass modulation.

    Every stage is a rotation by an angle theta. theta follows the signal itself (warp, fold,
    asymmetry) and an oscillator (sidebands). Because a rotation conserves energy for any
    theta, the waveform is bent in phase only: no clipping, no level explosion. The angle
    changes at audio rate and creates new partials, hence the oversampling. */
class PhaseDistortion {
public:
    static constexpr int kStages = 8;
    void prepare(double fs, int tick);
    void reset() noexcept;
    void setOversampling(ph830::Oversampling os) noexcept;
    int latency() const noexcept { return ph830::Oversampler::latency(os_); }
    void update(const Values& v) noexcept;
    void process(double* l, double* r, int n) noexcept;

private:
    struct Controls { double warp = 0, fold = 1, asym = 0, density = 4, theta = 0, fm = 0, fb = 0; };
    double step(std::size_t ch, double x) noexcept;

    double fs_ = 48000, rate_ = 96000, inc_ = 0, phase_ = 0, envCoeff_ = 0.001;
    int tick_ = 32;
    bool snap_ = true;
    ph830::Oversampling os_ = ph830::Oversampling::x2;
    Controls c_, d_;
    std::array<double, kStages> cosOff_ {}, sinOff_ {};
    struct Channel { std::array<double, kStages> s {}; double env = 0, fb = 0, dcIn = 0, dcOut = 0; ph830::Oversampler os; };
    std::array<Channel, 2> ch_;
};

} // namespace polar
