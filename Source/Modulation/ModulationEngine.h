#pragma once
#include "Parameters/Params.h"

namespace polar {

struct HostInfo { double bpm = 120; double beats = 0; bool playing = false; bool hasPosition = false; };

/** Length in beats of a sync choice; 0 = free running. Shared by LFOs, steps and the GUI. */
inline double syncBeats(int choice) noexcept {
    static constexpr double b[] = { 0, 32, 16, 8, 4, 2, 1, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 };
    return b[std::clamp(choice, 0, 12)];
}

enum class LfoShape { Sine, Triangle, Saw, Square, Random, SampleHold, SmoothRandom };

/** Static waveform; shape bends the symmetry. Also used to draw the GUI preview. */
double lfoWave(LfoShape s, double phase, double shape) noexcept;

/** All modulation sources, one value per control tick, range -1..1 (envelopes: 0..1). */
class ModulationEngine {
public:
    void prepare(double fs, int tick) noexcept;
    void reset() noexcept;
    void trigger() noexcept { trigger_ = true; }
    void setModWheel(double x) noexcept { wheel_ = x; }
    /** peak: highest input level during the previous tick. Returns true on a detected transient. */
    bool detect(const Values& v, double peak) noexcept;
    void tick(const Values& v, const HostInfo& host) noexcept;
    double value(ModSource s) const noexcept { return out_[static_cast<std::size_t>(s)]; }
    void setMotion(int track, double x) noexcept { out_[static_cast<std::size_t>(ModSource::Motion1) + static_cast<std::size_t>(track)] = x; }
    double lfoPhase(int i) const noexcept { return lfo_[static_cast<std::size_t>(i)].phase; }
    int step() const noexcept { return stepIndex_; }

private:
    struct Lfo { double phase = 0, held = 0, next = 0, drift = 0, run = 0; Random rng = Random(1u); };
    double dt_ = 0.00067;
    std::array<Lfo, kNumLfos> lfo_;
    std::array<double, kNumSources> out_ {};
    double env_ = 0, fast_ = 0, slow_ = 0, trans_ = 0, hold_ = 0, wheel_ = 0, stepPos_ = 0, stepOut_ = 0;
    int stepIndex_ = 0;
    bool trigger_ = false, transient_ = false;
};

} // namespace polar
