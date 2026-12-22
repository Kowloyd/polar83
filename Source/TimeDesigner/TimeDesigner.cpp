#include "TimeDesigner/TimeDesigner.h"

namespace polar {

double TimeLane::evaluate(double t, std::uint32_t seed) const noexcept {
    if (count == 0) return 0.0;
    if (t <= point[0].t) return point[0].v;
    if (t >= point[static_cast<std::size_t>(count - 1)].t) return point[static_cast<std::size_t>(count - 1)].v;
    int lo = 0, hi = count - 1;
    while (hi - lo > 1) { const int m = (lo + hi) / 2; (point[static_cast<std::size_t>(m)].t <= t ? lo : hi) = m; }
    const TimePoint& a = point[static_cast<std::size_t>(lo)]; const TimePoint& b = point[static_cast<std::size_t>(hi)];
    const double span = static_cast<double>(b.t) - a.t;
    if (span <= 1.0e-9) return b.v;
    const double x = (t - a.t) / span, bend = a.bend;
    double y = x;
    switch (a.curve) {
        case Curve::Linear: break;
        case Curve::Bezier: {                            // quadratic, control point moved by bend
            const double cx = 0.5 + 0.48 * bend, cy = 0.5 - 0.48 * bend, k = 1.0 - 2.0 * cx;
            const double u = std::abs(k) < 1.0e-6 ? x : (-cx + std::sqrt(std::max(0.0, cx * cx + k * x))) / k;
            y = 2.0 * u * (1.0 - u) * cy + u * u; break;
        }
        case Curve::Exponential: { const double k = 4.0 + 3.0 * bend; y = (std::exp(k * x) - 1.0) / (std::exp(k) - 1.0); break; }
        case Curve::Logarithmic: { const double k = 4.0 + 3.0 * bend; y = 1.0 - (std::exp(k * (1.0 - x)) - 1.0) / (std::exp(k) - 1.0); break; }
        case Curve::Step: return a.v;
        case Curve::Random:
        case Curve::SmoothRandom: {
            const double cells = std::max(2.0, std::floor(span * 64.0)), c = std::floor(x * cells), f = x * cells - c;
            const auto id = static_cast<std::uint32_t>(lo) * 4096u + static_cast<std::uint32_t>(c);
            auto noise = [&](std::uint32_t i, double cell) { return (cell <= 0.0 || cell >= cells) ? 0.0 : hashNoise(i, seed); };
            const double amount = 0.35 * (1.0 + bend);
            double n;
            if (a.curve == Curve::Random) { n = noise(id, std::max(c, 1.0)); y = c / cells; }
            else n = lerp(noise(id, c), noise(id + 1u, c + 1.0), smoothstep(f));
            return clamp01(lerp(a.v, b.v, y) + amount * n);
        }
        default: break;
    }
    return clamp01(lerp(a.v, b.v, y));
}

bool TimeLane::insert(TimePoint p) noexcept {
    if (count >= kMaxPoints) return false;
    int i = count++;
    while (i > 0 && point[static_cast<std::size_t>(i - 1)].t > p.t) { point[static_cast<std::size_t>(i)] = point[static_cast<std::size_t>(i - 1)]; --i; }
    point[static_cast<std::size_t>(i)] = p;
    return true;
}

void TimeLane::erase(int i) noexcept {
    if (i < 0 || i >= count) return;
    for (int k = i; k + 1 < count; ++k) point[static_cast<std::size_t>(k)] = point[static_cast<std::size_t>(k + 1)];
    --count;
}

void TimeDesigner::tick(const Values& v, const HostInfo& host) noexcept {
    const bool on = v.on(P::tdOn);
    const int mode = v.choice(P::tdMode), clock = v.choice(P::tdSync);
    if (v.choice(P::tdTrig) == 3 && host.playing && !wasPlaying_) start();
    wasPlaying_ = host.playing;
    // Cyclic modes start by themselves unless a trigger source is chosen; One Shot and Hold wait.
    if (on && !wasOn_ && (clock == 2 || (mode != OneShot && mode != Hold && v.choice(P::tdTrig) == 0))) start();
    wasOn_ = on;
    if (!on && running_) stop();

    if (on && running_) {
        // Host Tempo: the length is defined at 120 BPM and stretches with the tempo.
        const double length = v[P::tdLength];
        const double inc = dt_ / length * (clock == 0 ? 1.0 : host.bpm / 120.0);
        const bool locked = clock == 2 && host.playing && host.hasPosition && mode != RandomEvolution;
        if (locked) {
            const double raw = std::max(0.0, host.beats) / (length * 2.0);
            if (mode == Loop || mode == Reverse) { pos_ = wrap01(raw); pass_ = static_cast<std::uint32_t>(raw) + 1u; }
            else if (mode == PingPong) { const double w = std::fmod(raw, 2.0); pos_ = w < 1.0 ? w : 2.0 - w; }
            else { pos_ = std::min(raw, 1.0); finished_ = raw >= 1.0; }
        } else switch (mode) {
            case Loop: case Reverse: pos_ += inc; if (pos_ >= 1.0) { pos_ = wrap01(pos_); ++pass_; } break;
            case PingPong:
                pos_ += dir_ * inc;
                if (pos_ >= 1.0) { pos_ = 1.0; dir_ = -1; } else if (pos_ <= 0.0) { pos_ = 0.0; dir_ = 1; ++pass_; }
                break;
            case RandomEvolution:                         // eased journeys between random positions
                leg_ += inc / legLength_;
                if (leg_ >= 1.0) { from_ = to_; to_ = rng_.uni(); leg_ = 0.0; legLength_ = lerp(0.15, 0.6, rng_.uni()); ++pass_; }
                pos_ = lerp(from_, to_, smoothstep(leg_));
                break;
            default: pos_ += inc; if (pos_ >= 1.0) { pos_ = 1.0; finished_ = true; }
        }
        if (finished_ && mode == OneShot && !locked) { running_ = false; }
    }
    shown_ = mode == Reverse ? 1.0 - pos_ : pos_;
    // One Shot releases to the panel settings; Hold and all other modes keep control.
    const double goal = on && running_ && !(finished_ && mode == OneShot) ? 1.0 : 0.0;
    amount_ += std::clamp(goal - amount_, -dt_ / 0.25, dt_ / 0.03);
}

} // namespace polar
