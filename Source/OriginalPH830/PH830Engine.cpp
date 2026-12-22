#include "ph830/PH830Engine.h"
#include "ph830/Platform.h"
#include <algorithm>
#include <cmath>

namespace ph830 {

PH830Engine::PH830Engine() { prepare(48000.0); }

void PH830Engine::prepare(double sampleRate) {
    fs_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    const double controlRate = fs_ / kTick;
    modulation_.prepare(controlRate);
    channel_[0].prepare(fs_, controlRate, 1u);
    channel_[1].prepare(fs_, controlRate, 2u);
    for (auto* r : { &bypassMix_, &dryWet_, &width_, &trim_, &noiseGain_ }) r->prepare(fs_, 0.010);
    fadeIn_.prepare(fs_, 0.005);
    activeOs_ = params_.oversampling;
    reset();
}

void PH830Engine::reset() noexcept {
    modulation_.reset();
    for (auto& c : channel_) c.setOversampling(activeOs_);
    for (auto& d : delay_) d.fill(0.0);
    delayPos_ = 0;
    tickCounter_ = 0;
    fadeIn_.snap(1.0);
    firstBlock_ = true;
}

void PH830Engine::setParams(const EngineParams& p) noexcept {
    params_ = effectiveParams(p);
    if (params_.oversampling != activeOs_) applyOversampling();

    const Extensions& e = params_.ext;
    const double bypass = params_.bypass ? 1.0 : 0.0;
    const double mix    = e.mix ? e.mixAmount : 1.0;
    const double width  = e.width ? e.widthAmount : 1.0;
    const double trim   = e.trim ? std::pow(10.0, e.trimDb / 20.0) : 1.0;
    const double noise  = e.noise ? std::pow(10.0, e.noiseDb / 20.0) : 0.0;
    if (firstBlock_) {
        bypassMix_.snap(bypass); dryWet_.snap(mix); width_.snap(width);
        trim_.snap(trim); noiseGain_.snap(noise);
    } else {
        bypassMix_.set(bypass); dryWet_.set(mix); width_.set(width);
        trim_.set(trim); noiseGain_.set(noise);
    }
}

void PH830Engine::applyOversampling() noexcept {
    // The filter state is not transferable between rates: restart it and fade back in.
    activeOs_ = params_.oversampling;
    for (auto& c : channel_) c.setOversampling(activeOs_);
    tickCounter_ = 0;
    fadeIn_.snap(0.0);
    fadeIn_.set(1.0);
}

void PH830Engine::trigger() noexcept {
    modulation_.trigger(params_.ext.triggerMode);
    tickCounter_ = 0;   // act immediately instead of at the next control tick
}

void PH830Engine::setHostPhase(double cycles) noexcept {
    if (params_.ext.tempoSync) modulation_.setPhase(cycles);
}

bool PH830Engine::channelActive(int ch) const noexcept {
    const RemoteTarget t = params_.remoteTarget;
    const bool controlled = t == RemoteTarget::Both
                         || (ch == 0 ? t == RemoteTarget::Left : t == RemoteTarget::Right);
    const bool panel = params_.channel[static_cast<std::size_t>(ch)].phaseShift;
    return panel && (params_.remotePhaseOn || !controlled);
}

void PH830Engine::controlTick() noexcept {
    const auto drive = modulation_.tick(params_);
    const double depthScale = params_.ext.depthRange ? params_.ext.depthMultiply : 1.0;
    const double tolerance  = params_.ext.tolerance ? params_.ext.toleranceAmount : 0.0;
    for (std::size_t c = 0; c < 2; ++c) {
        channel_[c].controlTick(params_.channel[c], drive[c], depthScale, tolerance,
                                channelActive(static_cast<int>(c)), kTick);
        meters_.modulation[c].store(static_cast<float>(drive[c]), std::memory_order_relaxed);
        meters_.shiftHz[c].store(static_cast<float>(channel_[c].currentShiftHz()),
                                 std::memory_order_relaxed);
    }
    meters_.lfoPhase.store(static_cast<float>(modulation_.phase()), std::memory_order_relaxed);
}

double PH830Engine::noise() noexcept {
    noiseState_ ^= noiseState_ << 13;
    noiseState_ ^= noiseState_ >> 17;
    noiseState_ ^= noiseState_ << 5;
    return static_cast<double>(noiseState_) / 2147483648.0 - 1.0;
}

void PH830Engine::process(const double* inL, const double* inR,
                          double* outL, double* outR, int n) noexcept {
    const ScopedFlushDenormals noDenormals;
    if (n > 0) firstBlock_ = false;

    const int latency = latencySamples();
    std::array<double, 2> peakIn {}, peakOut {}, peakMix {};

    for (int i = 0; i < n; ++i) {
        if (tickCounter_ == 0) controlTick();
        if (++tickCounter_ == kTick) tickCounter_ = 0;

        std::array<double, 2> in { inL[i], inR[i] };
        const double ng = noiseGain_.next();
        const double fade = fadeIn_.next();
        std::array<double, 2> dry {}, wet {};

        for (std::size_t c = 0; c < 2; ++c) {
            if (!std::isfinite(in[c])) in[c] = 0.0;
            peakIn[c] = std::max(peakIn[c], std::abs(in[c]));

            delay_[c][static_cast<std::size_t>(delayPos_)] = in[c];
            dry[c] = delay_[c][static_cast<std::size_t>((delayPos_ - latency) & (kDelaySize - 1))];

            double y = channel_[c].process(in[c]);
            if (!std::isfinite(y)) { channel_[c].resetAudio(); tickCounter_ = 0; y = 0.0; }
            peakMix[c] = std::max(peakMix[c], channel_[c].mixerLevel());
            if (ng > 0.0) y += ng * noise();
            wet[c] = y * fade;
        }
        delayPos_ = (delayPos_ + 1) & (kDelaySize - 1);

        const double mix = dryWet_.next();
        const double width = width_.next();
        const double trim = trim_.next();
        const double byp = bypassMix_.next();

        double l = dry[0] + mix * (wet[0] - dry[0]);
        double r = dry[1] + mix * (wet[1] - dry[1]);
        if (width != 1.0) {
            const double m = 0.5 * (l + r), s = 0.5 * (l - r) * width;
            l = m + s; r = m - s;
        }
        l *= trim; r *= trim;
        if (byp >= 1.0) { l = dry[0]; r = dry[1]; }        // bit-exact when fully bypassed
        else { l += byp * (dry[0] - l); r += byp * (dry[1] - r); }

        outL[i] = l;
        outR[i] = r;
        peakOut[0] = std::max(peakOut[0], std::abs(l));
        peakOut[1] = std::max(peakOut[1], std::abs(r));
    }

    for (std::size_t c = 0; c < 2; ++c) {
        MeteringEngine::raise(meters_.inputPeak[c],  static_cast<float>(peakIn[c]));
        MeteringEngine::raise(meters_.outputPeak[c], static_cast<float>(peakOut[c]));
        MeteringEngine::raise(meters_.mixerPeak[c],  static_cast<float>(peakMix[c]));
    }
}

} // namespace ph830
