#pragma once
#include "EightStagePhaser.h"
#include "LDRModel.h"
#include "Oversampler.h"
#include "Parameters.h"
#include "Smoothing.h"

namespace ph830 {

/** One complete audio channel (ET-36 or ET-37): input level, eight-stage phaser,
    dry/wet mixer with opto switching, output level. No signal crosses between channels. */
class ChannelProcessor {
public:
    void prepare(double sampleRate, double controlRate, unsigned seed) noexcept {
        fs_ = sampleRate;
        inGain_.prepare(fs_, 0.005);
        outGain_.prepare(fs_, 0.005);
        phaseMix_.prepare(fs_, 0.020);          // PH205 / PH206 fade [B]
        ldr_.prepare(controlRate);
        ldr_.setSeed(seed);
        knob_.prepare(controlRate, 0.010);
        depth_.prepare(controlRate, 0.010);
        res_.prepare(controlRate, 0.010);
        setOversampling(Oversampling::x2);
    }

    void setOversampling(Oversampling os) noexcept {
        os_ = os;
        oversampler_.setMode(os);
        const double rate = fs_ * Oversampler::factor(os);
        phaser_.prepare(rate);
        mixHp_.prepare(rate, cal::kMixHpHz);
        resetAudio();
    }

    void resetAudio() noexcept {
        oversampler_.reset(); phaser_.reset(); mixHp_.reset(); snap_ = true;
    }

    static double inputGain(InputLevel l) noexcept {
        if (l == InputLevel::Minus20) return cal::kGainForMinus20;
        if (l == InputLevel::Plus20)  return cal::kGainForPlus20;
        return 1.0;
    }

    /** Called once per control tick, before the samples of that tick.
        drive: normalised modulation; phaseActive: panel switch and remote combined. */
    void controlTick(const ChannelParams& p, double drive, double depthScale,
                     double tolerance, bool phaseActive, int samplesPerTick) noexcept {
        if (snap_) {
            knob_.snap(p.shiftKnob); depth_.snap(p.intensity * depthScale); res_.snap(p.resonance);
            inGain_.snap(inputGain(p.input));
            outGain_.snap(p.output == OutputLevel::Minus20 ? cal::kOutputPad : 1.0);
            phaseMix_.snap(phaseActive ? 1.0 : 0.0);
        }
        inGain_.set(inputGain(p.input));
        outGain_.set(p.output == OutputLevel::Minus20 ? cal::kOutputPad : 1.0);
        phaseMix_.set(phaseActive ? 1.0 : 0.0);

        const double knob = knob_.next(p.shiftKnob);
        const double depth = depth_.next(p.intensity * depthScale);
        const double u = (knob - 0.5) + depth * drive * cal::kLfoVolts * cal::kKnobPerVolt;
        ldr_.setTolerance(tolerance);
        if (snap_) ldr_.snap(u); else ldr_.advance(u);

        EightStagePhaser::Coeffs G {};
        for (int i = 0; i < cal::kStages; ++i)
            G[static_cast<std::size_t>(i)] = phaser_.toG(ldr_.cornerHz(i));
        const double loop = cal::resonanceLoopGain(res_.next(p.resonance));
        if (snap_) phaser_.snapControls(G, loop);
        else       phaser_.rampControls(G, loop, samplesPerTick * Oversampler::factor(os_));
        snap_ = false;
    }

    double process(double x) noexcept {
        const double gain = inGain_.next();
        const double w = phaseMix_.next();
        const double dryGain = cal::kDryGainNormal + w * (cal::kDryGainPhase - cal::kDryGainNormal);
        const double wetGain = w * cal::kWetGain;

        const double y = oversampler_.process(x * gain, [&](double v) noexcept {
            const double buffered = opAmpLimit(v);
            const double wet = phaser_.process(buffered);
            return opAmpLimit(mixHp_.process(dryGain * buffered + wetGain * wet));
        });
        mixerPeak_ = std::abs(y);
        return y * outGain_.next();
    }

    /** Level ahead of the output switch: the point sensed by the BLOCK 2 LED circuit. */
    double mixerLevel() const noexcept { return mixerPeak_; }
    double currentShiftHz() const noexcept { return ldr_.cornerHz(0); }

private:
    double fs_ = 48000.0, mixerPeak_ = 0.0;
    Oversampling os_ = Oversampling::x2;
    bool snap_ = true;
    LinearRamp inGain_, outGain_, phaseMix_;
    ControlLag knob_, depth_, res_;
    LDRModel ldr_;
    EightStagePhaser phaser_;
    OnePoleHighPass mixHp_;
    Oversampler oversampler_;
};

} // namespace ph830
