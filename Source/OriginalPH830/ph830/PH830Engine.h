#pragma once
#include "ChannelProcessor.h"
#include "MeteringEngine.h"
#include "ModulationEngine.h"
#include "Parameters.h"
#include <array>

namespace ph830 {

/** Complete PH-830 signal processor. Depends only on the C++17 standard library.

    Threading: prepare() may be slow and must not run concurrently with audio. All other
    methods are real-time safe (no allocation, no locks) and belong to the audio thread;
    meters() may be read from any thread. */
class PH830Engine {
public:
    PH830Engine();

    void prepare(double sampleRate);
    void reset() noexcept;

    void setParams(const EngineParams& p) noexcept;

    /** Pulse on TRIG INPUT, effective at the next sample passed to process(). */
    void trigger() noexcept;
    /** Host synchronisation: LFO position in cycles. Ignored unless tempoSync is active. */
    void setHostPhase(double cycles) noexcept;

    /** Any block length; in-place processing is allowed. */
    void process(const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;

    int latencySamples() const noexcept { return latencyFor(params_.oversampling); }
    static int latencyFor(Oversampling os) noexcept { return Oversampler::latency(os); }

    MeteringEngine& meters() noexcept { return meters_; }

private:
    static constexpr int kTick = 8;                    // samples per control tick
    static constexpr int kDelaySize = 128;             // power of two, > maximum latency
    static_assert(Oversampler::kMaxLatency < kDelaySize, "delay line too short");

    void controlTick() noexcept;
    void applyOversampling() noexcept;
    bool channelActive(int ch) const noexcept;
    double noise() noexcept;

    double fs_ = 48000.0;
    EngineParams params_ {};
    Oversampling activeOs_ = Oversampling::x2;
    int tickCounter_ = 0;

    ModulationEngine modulation_;
    std::array<ChannelProcessor, 2> channel_ {};
    std::array<std::array<double, kDelaySize>, 2> delay_ {};
    int delayPos_ = 0;

    LinearRamp bypassMix_, dryWet_, width_, trim_, noiseGain_, fadeIn_;
    unsigned noiseState_ = 0x9E3779B9u;
    bool firstBlock_ = true;
    MeteringEngine meters_;
};

} // namespace ph830
