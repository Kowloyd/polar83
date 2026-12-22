#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Modal resonator: 32 decaying rotations per channel.

    Mode Feedback does two things, both incapable of creating energy: it lengthens the decay,
    and it lets neighbouring modes exchange energy through a small rotation driven by the
    output signal. The exchange moves energy upwards over time, as in gongs and cymbals. */
class Resonator {
public:
    static constexpr int kModes = 32;
    void prepare(double fs, int tick);
    void reset() noexcept;
    void update(const Values& v) noexcept;
    void process(double* l, double* r, int n) noexcept;          // wet signal only
    static double modeRatio(int type, int mode) noexcept;

private:
    using Bank = std::array<double, kModes>;
    struct Channel { Bank re {}, im {}, cr {}, ci {}, gain {}; double last = 0; };
    static double run(Channel&, double x, double coupling, double governor, bool odd) noexcept;

    double fs_ = 48000, tick_ = 32;
    std::array<Channel, 2> ch_;
    std::array<double, 7> key_ {};
    int type_ = -1;
    double coupling_ = 0, governor_ = 1;
    bool odd_ = false;
    // Loudness keeper: sustained tones can build up +20 dB in a resonance. The output is held near
    // the loudest recent input (30 s memory), so decaying tails are never pumped.
    double inPower_ = 0, inHeld_ = 0, outPower_ = 0, level_ = 1, levelStep_ = 0, powerCoeff_ = 0;
};

} // namespace polar
