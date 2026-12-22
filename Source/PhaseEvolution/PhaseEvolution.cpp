#include "PhaseEvolution/PhaseEvolution.h"

namespace polar {

const std::array<PhaseEvolution::Target, PhaseEvolution::kTargets>& PhaseEvolution::targets() noexcept {
    // Ordered by musical importance: Complexity opens the list from the top.
    static const std::array<Target, kTargets> t { {
        { P::mxFreq, 0.30f }, { P::rsFreq, 0.26f }, { P::mxOffset, 0.25f }, { P::spRotate, 0.20f },
        { P::mxFeedback, 0.14f }, { P::mxTwist, 0.45f }, { P::rsStretch, 0.12f }, { P::pdTension, 0.30f },
        { P::l1Rate, 0.20f }, { P::mxSpread, 0.25f }, { P::pdWarp, 0.40f }, { P::rsDensity, 0.30f },
        { P::mxStereo, 0.20f }, { P::l2Rate, 0.20f }, { P::pdDepth, 0.30f }, { P::spDiverge, 0.40f },
        { P::mxTime, 0.25f }, { P::fzFreq, 0.20f }, { P::pdRate, 0.25f }, { P::gfTime, 0.20f } } };
    return t;
}

void PhaseEvolution::reset() noexcept {
    from_.fill(0.0); to_.fill(0.0); now_.fill(0.0);
    time_ = 1.0; period_ = 1.0; amount_ = 0.0; config_ = -1; memoryCount_ = 0; seed_ = 0;
}

double PhaseEvolution::quantiseOctaves(double oct, double h) noexcept {
    // Fifths, fourths, thirds and octaves of just intonation, in octaves.
    static constexpr double steps[] = { -1.0, -0.58496, -0.41504, 0.0, 0.32193, 0.41504, 0.58496, 0.73697, 1.0 };
    const double octave = std::floor(oct + 0.5);
    double best = octave, error = 10.0;
    for (double s : steps) if (std::abs(oct - octave - s) < error) { error = std::abs(oct - octave - s); best = octave + s; }
    return lerp(oct, best, clamp01(1.25 * h));
}

void PhaseEvolution::draw(const Values& v) noexcept {
    const double mutation = v[P::evMutate], stable = v[P::evStable], random = v[P::evRandom], complex = v[P::evComplex];
    from_ = now_;
    if (memoryCount_ > 0 && rng_.uni() < v[P::evRepeat])
        to_ = memory_[rng_.next() % static_cast<unsigned>(std::min(memoryCount_, 4))];
    else {
        const int open = 2 + static_cast<int>(complex * (kTargets - 2) + 0.5);
        for (int i = 0; i < kTargets; ++i) {
            const auto k = static_cast<std::size_t>(i);
            // Low Randomness: mostly small steps. High: the whole range is equally likely.
            const double r = rng_.bi();
            const double step = lerp(r * r * r, r, random) * mutation * 1.6;
            const double home = (1.0 - 0.85 * stable) * (i < open ? 1.0 : 0.0);
            to_[k] = std::clamp(from_[k] * home + (i < open ? step : 0.0), -1.0, 1.0);
        }
        memory_[static_cast<std::size_t>(memoryCount_++ % 4)] = to_;
        if (memoryCount_ >= 1000) memoryCount_ = 4;
    }
    const bool rewire = complex > 0.6 && rng_.uni() < (complex - 0.6) * (1.0 - stable) * 2.0;
    if (rewire) config_ = static_cast<int>(rng_.next() % 6u);
    else if (rng_.uni() < 0.25 + 0.5 * stable) config_ = -1;
    period_ = v[P::evLength] * std::exp2(1.2 * random * rng_.bi());
    time_ = 0.0;
}

void PhaseEvolution::tick(const Values& v) noexcept {
    const bool on = v.on(P::evOn);
    const int seed = v.choice(P::evSeed);
    if (on && seed != seed_) { const double a = amount_; reset(); amount_ = a; seed_ = seed; rng_.setSeed(static_cast<std::uint32_t>(seed)); }
    amount_ = clamp01(amount_ + (on ? dt_ : -dt_) / 0.5);
    if (!on) { if (amount_ <= 0.0 && seed_ != 0) reset(); return; }
    time_ += dt_ * v[P::evSpeed] / period_;
    if (time_ >= 1.0) draw(v);
    const double x = smoothstep(time_);
    for (std::size_t i = 0; i < now_.size(); ++i) now_[i] = lerp(from_[i], to_[i], x);
}

} // namespace polar
