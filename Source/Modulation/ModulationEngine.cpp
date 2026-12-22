#include "Modulation/ModulationEngine.h"

namespace polar {

double lfoWave(LfoShape s, double p, double shape) noexcept {
    const double mid = std::clamp(0.5 + 0.48 * shape, 0.02, 0.98);
    const double q = p < mid ? 0.5 * p / mid : 0.5 + 0.5 * (p - mid) / (1.0 - mid);  // skewed phase
    switch (s) {
        case LfoShape::Sine:     return std::sin(2.0 * kPi * q);
        case LfoShape::Triangle: return q < 0.25 ? 4.0 * q : (q < 0.75 ? 2.0 - 4.0 * q : 4.0 * q - 4.0);
        case LfoShape::Saw:      return 2.0 * std::pow(p, std::exp2(2.0 * shape)) - 1.0;
        case LfoShape::Square:   return p < mid ? 1.0 : -1.0;
        default:                 return 0.0;
    }
}

void ModulationEngine::prepare(double fs, int tick) noexcept { dt_ = tick / fs; reset(); }

void ModulationEngine::reset() noexcept {
    for (std::size_t i = 0; i < lfo_.size(); ++i) {
        auto& l = lfo_[i];
        l = Lfo {}; l.rng.setSeed(static_cast<std::uint32_t>(101 + i));
        l.held = l.rng.bi(); l.next = l.rng.bi(); l.drift = l.rng.bi();
    }
    out_.fill(0.0);
    env_ = fast_ = slow_ = trans_ = hold_ = stepPos_ = stepOut_ = 0; stepIndex_ = 0;
    trigger_ = transient_ = false;
}

bool ModulationEngine::detect(const Values& v, double peak) noexcept {
    const double x = std::min(1.0, peak * dbToGain(v[P::envGain]));
    const double ms = x > env_ ? v[P::envAttack] : v[P::envRelease];
    env_ += (1.0 - std::exp(-dt_ * 1000.0 / ms)) * (x - env_);

    // A transient is a fast level estimate rising well above a slow one.
    fast_ += (1.0 - std::exp(-dt_ / (peak > fast_ ? 0.0010 : 0.030))) * (peak - fast_);
    slow_ += (1.0 - std::exp(-dt_ / 0.080)) * (peak - slow_);
    hold_ = std::max(0.0, hold_ - dt_);
    const double ratio = lerp(6.0, 1.3, v[P::trSense]), floor = lerp(0.05, 0.002, v[P::trSense]);
    transient_ = hold_ <= 0.0 && fast_ > floor && fast_ > slow_ * ratio;
    if (transient_) { hold_ = 0.06; trans_ = 1.0; }
    else trans_ *= std::exp(-dt_ * 1000.0 / v[P::trDecay]);
    return transient_;
}

void ModulationEngine::tick(const Values& v, const HostInfo& host) noexcept {
    for (int n = 0; n < kNumLfos; ++n) {
        const int b = P::l1Type + n * kLfoStride;
        auto at = [&](int field) { return b + field - P::l1Type; };
        auto& l = lfo_[static_cast<std::size_t>(n)];
        const auto shape = static_cast<LfoShape>(v.choice(at(P::l1Type)));
        const int mode = v.choice(at(P::l1Trig));
        const bool restart = (mode != 0 && trigger_) || (mode >= 2 && transient_);
        const double beats = syncBeats(v.choice(at(P::l1Sync)));

        double inc = v[at(P::l1Rate)] * dt_;
        bool cycle = false;
        if (beats > 0.0) inc = host.bpm / 60.0 / beats * dt_;
        if (restart) { l.phase = 0.0; l.run = 0.0; cycle = true; }
        else if (beats > 0.0 && host.playing && host.hasPosition && mode == 0) {
            const double p = wrap01(host.beats / beats);
            cycle = p < l.phase - 0.5; l.phase = p; l.run += inc;
        } else if (mode == 3 && l.run >= 1.0) l.phase = 0.999999;   // one shot: rest at the end
        else { l.phase += inc; l.run += inc; if (l.phase >= 1.0) { l.phase = wrap01(l.phase); cycle = true; } }
        if (cycle) { l.held = l.next; l.next = l.rng.bi(); }

        const double p = wrap01(l.phase + v[at(P::l1Phase)]), sh = v[at(P::l1Shape)];
        double x;
        switch (shape) {
            case LfoShape::Random:                                 // wandering noise, Rate = speed
                l.drift += std::min(1.0, 6.0 * inc) * (l.next * 1.5 - l.drift) + 0.4 * std::sqrt(std::min(1.0, inc)) * l.rng.bi();
                x = l.drift = std::clamp(l.drift, -1.0, 1.0); break;
            case LfoShape::SampleHold: x = l.held; break;
            case LfoShape::SmoothRandom: x = lerp(l.held, l.next, smoothstep(std::clamp((l.phase - 0.5) / std::max(0.05, 1.0 - 0.9 * std::abs(sh)) + 0.5, 0.0, 1.0))); break;
            default: x = lfoWave(shape, p, sh);
        }
        out_[static_cast<std::size_t>(n) + 1] = std::clamp(x * v[at(P::l1Depth)] + v[at(P::l1Offset)], -1.0, 1.0);
    }

    // Step sequencer
    const int length = std::max(1, v.choice(P::sqLength));
    const double sb = syncBeats(v.choice(P::sqSync));
    if (trigger_) stepPos_ = 0.0;
    else if (sb > 0.0 && host.playing && host.hasPosition) stepPos_ = std::max(0.0, host.beats / sb);
    else stepPos_ += (sb > 0.0 ? host.bpm / 60.0 / sb : v[P::sqRate]) * dt_;
    if (!(stepPos_ < 1.0e9)) stepPos_ = 0.0;
    stepPos_ = std::fmod(stepPos_, static_cast<double>(length));
    stepIndex_ = std::min(length - 1, static_cast<int>(stepPos_));
    const double glide = v[P::sqGlide];
    stepOut_ += (1.0 - std::exp(-dt_ / (0.001 + 0.4 * glide * glide))) * (v[P::step1 + stepIndex_] - stepOut_);

    out_[static_cast<std::size_t>(ModSource::Envelope)] = env_;
    out_[static_cast<std::size_t>(ModSource::Transient)] = trans_;
    out_[static_cast<std::size_t>(ModSource::Steps)] = stepOut_;
    out_[static_cast<std::size_t>(ModSource::ModWheel)] = wheel_;
    trigger_ = false;
}

} // namespace polar
