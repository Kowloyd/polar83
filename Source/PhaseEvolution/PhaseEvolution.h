#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Generative engine. It owns no sound: it moves a curated set of parameters around the
    values set on the panel ("home"), within ranges chosen to stay musical.

    Each period draws a new state = previous state mutated, pulled home by Stability, or one
    of the last four states with Repeat Probability. Equal seeds give equal evolutions. */
class PhaseEvolution {
public:
    struct Target { int param; float range; };          // range in normalised units
    static constexpr int kTargets = 20;
    static const std::array<Target, kTargets>& targets() noexcept;

    void prepare(double fs, int tick) noexcept { dt_ = tick / fs; reset(); }
    void reset() noexcept;
    void tick(const Values& v) noexcept;
    bool active() const noexcept { return amount_ > 0.0; }
    double offset(std::size_t i) const noexcept { return amount_ * now_[i]; }
    /** Matrix routing chosen by the engine, or -1 to follow the panel. */
    int matrixConfig() const noexcept { return amount_ > 0.5 ? config_ : -1; }
    /** Resonator frequency offsets snap to musical ratios as Harmonicity rises. */
    static double quantiseOctaves(double oct, double harmonicity) noexcept;

private:
    using State = std::array<double, kTargets>;
    void draw(const Values& v) noexcept;
    double dt_ = 0.00067, time_ = 1.0, period_ = 1.0, amount_ = 0.0;
    int config_ = -1, seed_ = 0, memoryCount_ = 0;
    State from_ {}, to_ {}, now_ {};
    std::array<State, 4> memory_ {};
    Random rng_;
};

} // namespace polar
