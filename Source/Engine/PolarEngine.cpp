#include "Engine/PolarEngine.h"

namespace polar {

void PolarEngine::prepare(double sampleRate) {
    fs_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    tick_ = tickFor(fs_);
    smooth_ = 1.0 - std::exp(-tick_ / (fs_ * 0.005));
    for (int i = 0; i < kNumParams; ++i) info_[static_cast<std::size_t>(i)] = paramInfo(i);
    mod_.prepare(fs_, tick_); player_.prepare(fs_, tick_); time_.prepare(fs_, tick_); evolution_.prepare(fs_, tick_);
    spectral_.prepare(fs_); routing_.prepare(fs_, tick_);
    for (auto* r : { &inGain_, &outGain_, &mix_, &width_, &bypass_, &mono_ }) r->prepare(fs_, 0.015);
    fade_.prepare(fs_, 0.010);
    release_ = 1.0 - std::exp(-1.0 / (0.12 * fs_));
    corrCoeff_ = 1.0 - std::exp(-1.0 / (0.25 * fs_));
    reset();
}

void PolarEngine::reset() noexcept {
    mod_.reset(); player_.reset(); time_.reset(); evolution_.reset(); spectral_.reset();
    const auto os = static_cast<ph830::Oversampling>(static_cast<int>(toPlain(paramInfo(P::oversample), base_[P::oversample])));
    routing_.reset(); routing_.setOversampling(os);
    for (auto& d : dry_) { d.reset(); d.setDelay(routing_.latency()); }
    dcIn_.fill(0.0); dcOut_.fill(0.0);
    limiter_ = 1.0; corrLR_ = corrL_ = corrR_ = 0.0; peak_ = 0.0; pos_ = 0;
    cached_.fill(-1.0);
    first_ = true; transient_ = false;
    fade_.snap(1.0);
}

void PolarEngine::trigger(Trigger source) noexcept {
    mod_.trigger();
    player_.restart();
    routing_.vintage.trigger();
    const int mode = static_cast<int>(toPlain(paramInfo(P::tdTrig), base_[P::tdTrig]));
    if (source == Trigger::Button || mode == 1) time_.start();
}

void PolarEngine::refresh(int i, double norm) noexcept {
    const auto k = static_cast<std::size_t>(i);
    if (norm == cached_[k]) return;
    cached_[k] = norm;
    v_.v[k] = toPlain(info_[k], norm);
}

void PolarEngine::controlTick() noexcept {
    timeline.update();
    motion.update();
    std::array<double, kNumParams> t;
    for (std::size_t i = 0; i < t.size(); ++i) t[i] = base_[i];

    // Switches and settings of the modulators themselves take effect immediately.
    for (int i = 0; i < kNumParams; ++i) if (!info_[static_cast<std::size_t>(i)].continuous() || !info_[static_cast<std::size_t>(i)].mod) refresh(i, t[static_cast<std::size_t>(i)]);
    if (first_) for (int i = 0; i < kNumParams; ++i) { eff_[static_cast<std::size_t>(i)] = t[static_cast<std::size_t>(i)]; refresh(i, t[static_cast<std::size_t>(i)]); }

    const bool open = v_.choice(P::mode) != static_cast<int>(Mode::Vintage);
    transient_ = mod_.detect(v_, peak_);
    peak_ = 0.0;
    if (transient_ && v_.choice(P::tdTrig) == 2 && !time_.running()) time_.start();
    mod_.tick(v_, host_);
    time_.tick(v_, host_);
    evolution_.tick(v_);
    if (host_.playing) host_.beats += host_.bpm / 60.0 * tick_ / fs_;     // the host reports once per block
    player_.tick(motion.get(), v_);

    int config = -1;
    if (open) {                                                  // Vintage stays exactly what the panel shows
        const auto& rec = motion.get();
        for (std::size_t k = 0; k < 4; ++k) {
            const double x = player_.playing() && rec.param[k] >= 0 ? player_.value(k) : 0.0;
            mod_.setMotion(static_cast<int>(k), player_.playing() && rec.param[k] >= 0 ? 2.0 * x - 1.0 : 0.0);
            if (player_.playing() && rec.param[k] >= 0) {
                auto& y = t[static_cast<std::size_t>(rec.param[k])];
                y = clamp01(y + v_[P::mrDepth] * (x - y));
            }
        }
        if (time_.amount() > 0.0)
            for (const auto& lane : timeline.get().lane)
                if (lane.active()) {
                    auto& y = t[static_cast<std::size_t>(lane.param)];
                    y = lerp(y, lane.evaluate(time_.position(), time_.pass()), time_.amount());
                }
        if (evolution_.active()) {
            const auto& targets = PhaseEvolution::targets();
            for (std::size_t k = 0; k < targets.size(); ++k) {
                double off = evolution_.offset(k) * targets[k].range;
                if (targets[k].param == P::rsFreq) {
                    const double octaves = std::log2(static_cast<double>(info_[P::rsFreq].max) / info_[P::rsFreq].min);
                    off = PhaseEvolution::quantiseOctaves(off * octaves, v_[P::evHarmonic]) / octaves;
                }
                auto& y = t[static_cast<std::size_t>(targets[k].param)];
                y = clamp01(y + off);
            }
            config = evolution_.matrixConfig();
        }
        for (int r = 0; r < kNumRoutes; ++r) {
            const int b = P::m1Src + 3 * r, src = v_.choice(b), dst = v_.choice(b + 1);
            if (src == 0 || dst == 0) continue;
            t[static_cast<std::size_t>(kDests.toParam[static_cast<std::size_t>(dst)])] += v_[b + 2] * mod_.value(static_cast<ModSource>(src));
        }
    }
    for (int i = 0; i < kNumParams; ++i) {
        const auto k = static_cast<std::size_t>(i);
        if (info_[k].mod && info_[k].continuous()) {
            const double d = clamp01(t[k]) - eff_[k];
            eff_[k] = std::abs(d) < 1.0e-6 ? clamp01(t[k]) : eff_[k] + smooth_ * d;
            refresh(i, eff_[k]);
        } else eff_[k] = t[k];
        telemetry.effective[k].store(static_cast<float>(eff_[k]), std::memory_order_relaxed);
    }

    const auto os = static_cast<ph830::Oversampling>(v_.choice(P::oversample));
    if (2 * ph830::Oversampler::latency(os) != routing_.latency()) {
        routing_.setOversampling(os);
        for (auto& d : dry_) { d.reset(); d.setDelay(routing_.latency()); }
        fade_.snap(0.0); fade_.set(1.0);
    }
    if (freezeIn.update() && freezeIn.get().valid) routing_.freeze.restore(freezeIn.get().settings);
    if (spectrumIn.update()) spectral_.restore(spectrumIn.get());
    spectral_.update(v_);
    if (spectral_.takeFresh()) spectrumOut.publish(spectral_.captured());
    if (routing_.update(v_, config)) freezeOut.publish({ routing_.freeze.captured(), true });

    auto put = [this](LinearRamp& r, double x) { if (first_) r.snap(x); else r.set(x); };
    put(inGain_, dbToGain(v_[P::inGain])); put(outGain_, dbToGain(v_[P::outGain]));
    put(mix_, v_[P::mix]); put(width_, v_[P::width]);
    put(bypass_, v_.on(P::bypass) ? 1.0 : 0.0); put(mono_, v_.on(P::mono) ? 1.0 : 0.0);
    first_ = false;

    auto store = [](std::atomic<float>& a, double x) { a.store(static_cast<float>(x), std::memory_order_relaxed); };
    for (int s = 0; s < kNumSources; ++s) store(telemetry.source[static_cast<std::size_t>(s)], mod_.value(static_cast<ModSource>(s)));
    store(telemetry.timePos, time_.position()); store(telemetry.reduction, limiter_);
    store(telemetry.vintagePhase, routing_.vintage.meters().lfoPhase.load(std::memory_order_relaxed));
    for (std::size_t c = 0; c < 2; ++c) store(telemetry.shiftHz[c], routing_.vintage.meters().shiftHz[c].load(std::memory_order_relaxed));
    store(telemetry.matrixConfig, config >= 0 ? config : v_.choice(P::mxConfig));
    store(telemetry.correlation, corrLR_ / std::sqrt(corrL_ * corrR_ + 1.0e-12));
    telemetry.timeRunning.store(time_.running(), std::memory_order_relaxed);
    telemetry.step.store(mod_.step(), std::memory_order_relaxed);
}

void PolarEngine::process(const double* inL, const double* inR, double* outL, double* outR, int n) noexcept {
    const ph830::ScopedFlushDenormals noDenormals;
    std::array<double, kMaxTick> l, r, dl, dr, gain;
    int done = 0;
    while (done < n) {
        if (pos_ == 0) controlTick();
        const int m = std::min(n - done, tick_ - pos_);
        std::array<double, 2> peakIn {}, peakWet {}, peakOut {};
        for (int i = 0; i < m; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const double a = std::isfinite(inL[done + i]) ? inL[done + i] : 0.0;
            const double b = std::isfinite(inR[done + i]) ? inR[done + i] : 0.0;
            dl[k] = dry_[0].process(a); dr[k] = dry_[1].process(b);
            const double g = gain[k] = inGain_.next();
            l[k] = std::clamp(a * g, -16.0, 16.0); r[k] = std::clamp(b * g, -16.0, 16.0);
            peakIn[0] = std::max(peakIn[0], std::abs(l[k])); peakIn[1] = std::max(peakIn[1], std::abs(r[k]));
        }
        peak_ = std::max({ peak_, peakIn[0], peakIn[1] });
        // The master "dry" is the signal after Input Gain; bypass uses the untouched input.
        const bool open = v_.choice(P::mode) != static_cast<int>(Mode::Vintage);
        if (open) spectral_.process(l.data(), r.data(), m);
        routing_.process(l.data(), r.data(), m);

        const int safety = v_.choice(P::safety);
        for (int i = 0; i < m; ++i) {
            const auto k = static_cast<std::size_t>(i);
            double a = l[k], b = r[k];
            if (!std::isfinite(a) || !std::isfinite(b)) {        // last line of defence
                routing_.reset(); routing_.setOversampling(static_cast<ph830::Oversampling>(v_.choice(P::oversample)));
                spectral_.reset(); dcIn_.fill(0.0); dcOut_.fill(0.0);
                std::fill(l.begin(), l.end(), 0.0); std::fill(r.begin(), r.end(), 0.0);
                fade_.snap(0.0); fade_.set(1.0); a = b = 0.0;
            }
            if (open) {                                          // 3 Hz DC blocker on the wet path
                const double p = 1.0 - 2.0 * kPi * 3.0 / fs_;
                const double x = a - dcIn_[0] + p * dcOut_[0], y = b - dcIn_[1] + p * dcOut_[1];
                dcIn_ = { a, b }; dcOut_ = { x, y }; a = x; b = y;
            }
            const double f = fade_.next(); a *= f; b *= f;
            peakWet[0] = std::max(peakWet[0], std::abs(a)); peakWet[1] = std::max(peakWet[1], std::abs(b));

            const double mix = mix_.next(), w = width_.next(), og = outGain_.next(), by = bypass_.next(), mo = mono_.next();
            const double da = dl[k] * gain[k], db = dr[k] * gain[k];
            a = da + mix * (a - da); b = db + mix * (b - db);
            const double mid = 0.5 * (a + b), side = 0.5 * (a - b) * w * (1.0 - mo);
            a = (mid + side) * og; b = (mid - side) * og;

            if (safety == 1) { a = softLimit(a, 0.8, 0.19); b = softLimit(b, 0.8, 0.19); }
            else if (safety == 2) {                              // instant attack, zero latency
                const double top = std::max(std::abs(a), std::abs(b)), want = top > 0.97 ? 0.97 / top : 1.0;
                limiter_ = want < limiter_ ? want : limiter_ + release_ * (1.0 - limiter_);
                if (limiter_ * top > 0.97) limiter_ = want;
                a *= limiter_; b *= limiter_;
            } else limiter_ = 1.0;
            if (by >= 1.0) { a = dl[k]; b = dr[k]; }             // bit-exact
            else if (by > 0.0) { a += by * (dl[k] - a); b += by * (dr[k] - b); }

            corrLR_ += corrCoeff_ * (a * b - corrLR_); corrL_ += corrCoeff_ * (a * a - corrL_); corrR_ += corrCoeff_ * (b * b - corrR_);
            peakOut[0] = std::max(peakOut[0], std::abs(a)); peakOut[1] = std::max(peakOut[1], std::abs(b));
            outL[done + i] = a; outR[done + i] = b;
        }
        for (std::size_t c = 0; c < 2; ++c) {
            Telemetry::raise(telemetry.in[c], peakIn[c]); Telemetry::raise(telemetry.wet[c], peakWet[c]); Telemetry::raise(telemetry.out[c], peakOut[c]);
        }
        pos_ = (pos_ + m) % tick_;
        done += m;
    }
}

} // namespace polar
