#include "Resonator/Resonator.h"

namespace polar {

double Resonator::modeRatio(int type, int m) noexcept {
    const double n = m + 1.0;
    switch (type) {
        case 0: return n;                                                   // Harmonic
        case 1: return n * std::sqrt((1.0 + 0.0022 * n * n) / 1.0022);      // Inharmonic: stiff string
        case 2: {                                                           // Metallic: free bar, then plate-like
            static constexpr double bar[] = { 1, 2.756, 5.404, 8.933, 13.34 };
            return (m % 2 == 0 && m < 10) ? bar[m / 2] : 1.0 + 0.61 * std::pow(n, 1.18);
        }
        case 3: {                                                           // Bell: hum, prime, tierce, quint ...
            static constexpr double bell[] = { 0.5, 1, 1.183, 1.506, 2, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796, 8.215 };
            return m < 12 ? bell[m] : 8.215 + 0.93 * (m - 11);
        }
        case 4: {                                                           // Industrial: beating clusters
            const int cluster = m / 4, k = m % 4;
            return (1.0 + 1.37 * cluster + 0.21 * cluster * cluster) * (1.0 + 0.013 * k * (1 + cluster % 3));
        }
        default: {                                                          // Experimental: golden-ratio lattice
            const double g = std::fmod(m * 0.6180339887498949, 1.0);
            return std::exp2(g + static_cast<double>(m / 7));
        }
    }
}

void Resonator::prepare(double fs, int tick) { fs_ = fs; tick_ = tick; powerCoeff_ = 1.0 - std::exp(-1.0 / (0.06 * fs)); reset(); }

void Resonator::reset() noexcept {
    for (auto& c : ch_) c = Channel {};
    type_ = -1; governor_ = 1.0;
    inPower_ = inHeld_ = outPower_ = levelStep_ = 0.0; level_ = 1.0;
}

void Resonator::update(const Values& v) noexcept {
    const int type = v.choice(P::rsType);
    const double fb = v[P::rsFeedback];
    coupling_ = 0.10 * fb * fb * 48000.0 / fs_;             // same exchange per second at every rate

    // Safety: above this stored energy the whole bank decays a little faster.
    double energy = 0.0;
    for (auto& c : ch_) for (std::size_t i = 0; i < kModes; ++i) energy += c.re[i] * c.re[i] + c.im[i] * c.im[i];
    if (!std::isfinite(energy)) { reset(); energy = 0.0; }
    governor_ = 1.0 - 48000.0 / fs_ * std::min(0.002, 0.00002 * std::max(0.0, energy - 6.0));

    inHeld_ = std::max(inPower_, inHeld_ * std::exp(-tick_ / (30.0 * fs_)));
    const double want = std::min(1.0, 1.2 * std::sqrt((inHeld_ + 1.0e-10) / (outPower_ + 1.0e-10)));
    levelStep_ = (want - level_) * (want < level_ ? 0.02 : 0.002) / tick_;

    const std::array<double, 7> key { v[P::rsFreq], v[P::rsResonance], v[P::rsDecay], v[P::rsDamping],
                                      v[P::rsStretch] + 10.0 * fb, v[P::rsDensity], v[P::rsDetune] };
    if (key == key_ && type == type_) return;
    key_ = key; type_ = type;

    const double density = v[P::rsDensity], stretch = 1.0 + v[P::rsStretch];
    const double norm = 1.35 / std::sqrt(density);
    const double sharp = 0.5 * (1.0 - 0.62 * v[P::rsResonance]);          // 0.5 = noise-normalised
    for (std::size_t c = 0; c < 2; ++c)
        for (int m = 0; m < kModes; ++m) {
            const auto i = static_cast<std::size_t>(m);
            const double ratio = std::pow(modeRatio(type, m), stretch);
            const double side = (c == 0 ? -1.0 : 1.0) * ((m % 2) ? 1.0 : -0.6);
            const double hz = v[P::rsFreq] * ratio * (1.0 + 0.012 * v[P::rsDetune] * side);
            const double limit = 0.45 * std::min(fs_, 48000.0);
            const double keep = std::clamp((limit - hz) / (0.1 * limit), 0.0, 1.0);
            const double damp = 1.0 + 6.0 * v[P::rsDamping] * v[P::rsDamping] * std::max(0.0, hz / 1000.0);
            const double t60 = std::clamp(v[P::rsDecay] * (1.0 + 2.0 * fb) / damp, 0.02, 120.0);
            const double r = std::exp(-6.907755 / (t60 * fs_));
            const double w = 2.0 * kPi * std::min(hz, 0.49 * fs_) / fs_;
            auto& b = ch_[c];
            b.cr[i] = r * std::cos(w); b.ci[i] = r * std::sin(w);
            const double weight = std::clamp(density - m, 0.0, 1.0) * keep / std::pow(1.0 + 0.12 * m, 0.7);
            // Reference 48 kHz so that the level does not depend on the sample rate.
            const double loss = 1.0 - std::exp(-2.0 * 6.907755 / (t60 * 48000.0));
            b.gain[i] = norm * weight * std::pow(loss, sharp) * (48000.0 / fs_) * ((m % 3) == 1 ? -1.0 : 1.0);
        }
}

double Resonator::run(Channel& c, double x, double coupling, double governor, bool odd) noexcept {
    double* re = c.re.data(); double* im = c.im.data();
    const double* cr = c.cr.data(); const double* ci = c.ci.data(); const double* g = c.gain.data();
    if (coupling > 0.0) {
        const double s = coupling * std::clamp(c.last, -1.0, 1.0), q = std::sqrt(1.0 - s * s);
        for (int i = odd ? 1 : 0; i + 1 < kModes; i += 2) {
            const double a = re[i], b = re[i + 1], d = im[i], e = im[i + 1];
            re[i] = q * a - s * b; re[i + 1] = s * a + q * b;
            im[i] = q * d - s * e; im[i + 1] = s * d + q * e;
        }
    }
    double sum = 0.0;
    for (int i = 0; i < kModes; ++i) {
        const double a = re[i], b = im[i];
        re[i] = governor * (cr[i] * a - ci[i] * b) + g[i] * x;
        im[i] = governor * (ci[i] * a + cr[i] * b);
    }
    for (int i = 0; i < kModes; ++i) sum += im[i];               // sine phase: starts from zero
    c.last = sum;
    return softLimit(sum, 0.9, 0.6);
}

void Resonator::process(double* l, double* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        inPower_ += powerCoeff_ * (0.5 * (l[i] * l[i] + r[i] * r[i]) - inPower_);
        const double a = run(ch_[0], l[i], coupling_, governor_, odd_), b = run(ch_[1], r[i], coupling_, governor_, odd_);
        outPower_ += powerCoeff_ * (0.5 * (a * a + b * b) - outPower_);
        level_ += levelStep_;
        l[i] = level_ * a; r[i] = level_ * b;
        odd_ = !odd_;
    }
}

} // namespace polar
