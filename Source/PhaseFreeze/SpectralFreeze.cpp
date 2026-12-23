#include "PhaseFreeze/SpectralFreeze.h"

namespace polar {

void SpectralFreeze::prepare(double fs) {
    fs_ = fs;
    const auto n = static_cast<std::size_t>(kSize);
    for (std::size_t c = 0; c < 2; ++c) {
        ring_[c].assign(n, 0.0); out_[c].assign(n, 0.0);
        mag_[c].assign(static_cast<std::size_t>(kBins), 0.0); phase_[c].assign(static_cast<std::size_t>(kBins), 0.0);
    }
    window_.resize(n); re_.assign(n, 0.0); im_.assign(n, 0.0); scratch_.assign(static_cast<std::size_t>(kBins) + 1, 0.0);
    cosT_.resize(n / 2); sinT_.resize(n / 2); rev_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        window_[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / kSize);
        int r = 0;
        for (int b = 0; b < kOrder; ++b) if (i & (std::size_t { 1 } << b)) r |= 1 << (kOrder - 1 - b);
        rev_[i] = r;
    }
    for (std::size_t i = 0; i < n / 2; ++i) {
        cosT_[i] = std::cos(2.0 * kPi * static_cast<double>(i) / kSize);
        sinT_[i] = std::sin(2.0 * kPi * static_cast<double>(i) / kSize);
    }
    level_.prepare(fs, 0.15); live_.prepare(fs, 0.03);
    reset();
}

void SpectralFreeze::reset() noexcept {
    for (std::size_t c = 0; c < 2; ++c) for (auto* v : { &ring_[c], &out_[c], &mag_[c], &phase_[c] }) std::fill(v->begin(), v->end(), 0.0);
    // Hosts reset plugins when playback starts or the sample rate changes: a held sound survives.
    const bool held = store_.valid && (keep_ || (hold_ && captured_));
    ringPos_ = outPos_ = hopCount_ = wait_ = 0;
    hold_ = captured_ = keep_ = false;
    level_.snap(0.0); live_.snap(1.0);
    if (held) { load(); keep_ = true; }
}

void SpectralFreeze::load() noexcept {
    const double ratio = fs_ / store_.sampleRate;                    // the same pitch at another sample rate
    for (std::size_t c = 0; c < 2; ++c)
        for (int b = 0; b < kBins; ++b) {
            const double src = b * ratio;
            const int s = static_cast<int>(src);
            const auto i = static_cast<std::size_t>(b), k = static_cast<std::size_t>(std::min(s, kBins - 1));
            const double next = s + 1 < kBins ? store_.mag[c][k + 1] : 0.0;
            // Fewer bins per hertz at higher rates: scale so that the power stays the same.
            mag_[c][i] = s < kBins ? lerp(store_.mag[c][k], next, src - s) * std::sqrt(ratio) : 0.0;
            phase_[c][i] = 2.0 * kPi * rng_.uni();
        }
    captured_ = true;
}

void SpectralFreeze::restore(const Spectrum& s) noexcept {
    if (!s.valid) return;
    store_ = s;
    keep_ = !hold_;
    load();
}

void SpectralFreeze::fft(bool inverse) noexcept {
    for (int i = 0; i < kSize; ++i) {
        const int j = rev_[static_cast<std::size_t>(i)];
        if (j > i) { std::swap(re_[static_cast<std::size_t>(i)], re_[static_cast<std::size_t>(j)]);
                     std::swap(im_[static_cast<std::size_t>(i)], im_[static_cast<std::size_t>(j)]); }
    }
    for (int len = 2; len <= kSize; len *= 2) {
        const int half = len / 2, stride = kSize / len;
        for (int s = 0; s < kSize; s += len)
            for (int k = 0; k < half; ++k) {
                const auto t = static_cast<std::size_t>(k * stride);
                const double wr = cosT_[t], wi = inverse ? sinT_[t] : -sinT_[t];
                const auto a = static_cast<std::size_t>(s + k), b = a + static_cast<std::size_t>(half);
                const double xr = re_[b] * wr - im_[b] * wi, xi = re_[b] * wi + im_[b] * wr;
                re_[b] = re_[a] - xr; im_[b] = im_[a] - xi; re_[a] += xr; im_[a] += xi;
            }
    }
}

void SpectralFreeze::update(const Values& v) noexcept {
    const bool hold = v.on(P::sfHold);
    // Wait one window after Hold, so that pressing it on an attack captures that attack.
    if (hold && !hold_) {
        if (!keep_) { captured_ = false; wait_ = kSize / 2; }
        keep_ = false;
    }
    hold_ = hold;
    level_.set(hold && captured_ ? v[P::sfLevel] : 0.0);
    live_.set(hold && captured_ ? v[P::sfInput] : 1.0);
    shift_ = std::exp2(v[P::sfShift] / 12.0);
    blur_ = v[P::sfBlur]; motion_ = v[P::sfMotion];
}

void SpectralFreeze::capture() noexcept {
    for (std::size_t i = 0; i < static_cast<std::size_t>(kSize); ++i) {      // both channels in one transform
        const auto k = (static_cast<std::size_t>(ringPos_) + i) & static_cast<std::size_t>(kSize - 1);
        re_[i] = ring_[0][k] * window_[i]; im_[i] = ring_[1][k] * window_[i];
    }
    fft(false);
    for (int b = 0; b < kBins; ++b) {
        const auto i = static_cast<std::size_t>(b), j = static_cast<std::size_t>((kSize - b) & (kSize - 1));
        mag_[0][i] = 0.5 * std::hypot(re_[i] + re_[j], im_[i] - im_[j]);
        mag_[1][i] = 0.5 * std::hypot(im_[i] + im_[j], re_[j] - re_[i]);
        phase_[0][i] = 2.0 * kPi * rng_.uni(); phase_[1][i] = 2.0 * kPi * rng_.uni();
        for (std::size_t c = 0; c < 2; ++c) store_.mag[c][i] = static_cast<float>(mag_[c][i]);
    }
    store_.sampleRate = fs_;
    store_.valid = captured_ = fresh_ = true;
}

void SpectralFreeze::render() noexcept {
    std::fill(re_.begin(), re_.end(), 0.0); std::fill(im_.begin(), im_.end(), 0.0);
    const double advance = 2.0 * kPi * kHop / kSize;
    for (std::size_t c = 0; c < 2; ++c) {
        const Real& m = mag_[c];
        const int blur = static_cast<int>(blur_ * 24.0);
        double acc = 0.0;                                            // prefix sums give a constant-cost blur
        scratch_[0] = 0.0;
        for (int b = 0; b < kBins; ++b) { acc += m[static_cast<std::size_t>(b)] * m[static_cast<std::size_t>(b)]; scratch_[static_cast<std::size_t>(b) + 1] = acc; }
        for (int b = 2; b < kBins - 1; ++b) {
            const double src = b / shift_;
            const int s = static_cast<int>(src);
            if (s >= kBins - 2) break;
            double a;
            if (blur > 0) {
                const int lo = std::max(0, s - blur), hi = std::min(kBins, s + blur + 1);
                a = std::sqrt(std::max(0.0, (scratch_[static_cast<std::size_t>(hi)] - scratch_[static_cast<std::size_t>(lo)]) / (hi - lo)));
            } else {
                const auto k = static_cast<std::size_t>(s);
                a = m[k] + (src - s) * (m[k + 1] - m[k]);
            }
            const auto i = static_cast<std::size_t>(b), j = static_cast<std::size_t>(kSize - b);
            double& ph = phase_[c][i];
            ph = std::fmod(ph + advance * b + motion_ * kPi * rng_.bi(), 2.0 * kPi);
            const double x = a * std::cos(ph), y = a * std::sin(ph);
            // Channel 0 is the real part, channel 1 the imaginary part of the output.
            if (c == 0) { re_[i] += x; im_[i] += y; re_[j] += x; im_[j] -= y; }
            else        { re_[i] -= y; im_[i] += x; re_[j] += y; im_[j] += x; }
        }
    }
    fft(true);
    const double g = 1.0 / kSize * (2.0 / 3.0) * 1.6;                // Hann^2 at 4x overlap, power make-up
    for (int i = 0; i < kSize; ++i) {
        const auto k = static_cast<std::size_t>((outPos_ + i) & (kSize - 1)), q = static_cast<std::size_t>(i);
        out_[0][k] += g * window_[q] * re_[q];
        out_[1][k] += g * window_[q] * im_[q];
    }
}

void SpectralFreeze::process(double* l, double* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        const auto p = static_cast<std::size_t>(ringPos_);
        ring_[0][p] = l[i]; ring_[1][p] = r[i];
        ringPos_ = (ringPos_ + 1) & (kSize - 1);
        if (hold_ && !captured_ && --wait_ <= 0) { capture(); hopCount_ = 0; }
        const double live = live_.next(), level = level_.next();
        l[i] *= live; r[i] *= live;
        if (!captured_ || (!hold_ && level <= 0.0)) continue;
        if (hopCount_ == 0) render();
        hopCount_ = (hopCount_ + 1) % kHop;
        const auto q = static_cast<std::size_t>(outPos_);
        l[i] += level * out_[0][q]; r[i] += level * out_[1][q];
        out_[0][q] = out_[1][q] = 0.0;
        outPos_ = (outPos_ + 1) & (kSize - 1);
    }
}

} // namespace polar
