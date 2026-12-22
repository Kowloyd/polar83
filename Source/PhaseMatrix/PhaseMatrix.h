#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Complete description of one phase network. Phase Freeze stores a copy of this. */
struct MatrixSettings {
    int    config = 0, stages = 6;
    double freq = 700, spread = 1, lineOffset = 1, stereoOffset = 0.3;
    double feedback = 0.5, cross = 0, twist = 0.3, timeMs = 0.02, lowCut = 30, highCut = 14000;
    double pan = 0;                       // used by Phase Freeze only
    bool   invert = false;
    static MatrixSettings from(const Values& v) noexcept;
};

/** Four all-pass lines (A, B = left; C, D = right) inside a 4x4 feedback matrix.

      x = I * input + F * filtered(delay(y)) + S * y      y = AllPass(x)

    Stability: the all-pass lines are lossless rotations, loop filters and delay interpolation
    have gain <= 1, and F = feedback * (orthogonal or contracting matrix) with |feedback| < 1.
    A soft limiter at each line input bounds the level. */
class PhaseMatrix {
public:
    static constexpr int kLines = 4, kStages = 12;

    void prepare(double fs, int tick);
    void reset() noexcept;
    void update(const MatrixSettings& s) noexcept;                   // once per control tick
    void process(double* l, double* r, int n) noexcept;              // wet signal only

    /** Steady-state wet gain (left output) for the same signal on both inputs. GUI and tests. */
    static double response(const MatrixSettings& s, double fs, double hz) noexcept;
    /** Feedback links of a configuration, for the network drawing. */
    static std::array<std::array<double, kLines>, kLines> links(const MatrixSettings& s) noexcept { return target(s).F; }

private:
    using Mat = std::array<std::array<double, kLines>, kLines>;
    struct Network { Mat F {}, S {}; std::array<double, kLines> in {}, out {}; };
    static Network target(const MatrixSettings&) noexcept;

    double fs_ = 48000; int tick_ = 32;
    double blend_ = 1;
    bool snap_ = true;
    Network net_;
    std::array<std::array<AllPassCoeff, kStages>, kLines> co_ {}, step_ {};
    std::array<std::array<double, kStages>, kLines> state_ {};
    std::array<DelayLine, kLines> delay_;
    std::array<LoopFilter, kLines> filter_ {};
    double time_ = 1, timeStep_ = 0, gLow_ = 0, gHigh_ = 1;
    std::array<double, 2> panGain_ { 1, 1 };
};

} // namespace polar
