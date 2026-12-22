// JUCE-free DSP tests. Results describe the simulation, not measurements of real hardware.
#include "ph830/PH830Engine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <vector>

using namespace ph830;

namespace {
int failures = 0, checks = 0;
constexpr double kPi = cal::kPi;

void check(bool ok, const std::string& what, double got, double want) {
    ++checks;
    if (!ok) ++failures;
    std::printf("[%s] %s  got %.6g  want %.6g\n", ok ? " ok " : "FAIL", what.c_str(), got, want);
}
void near(const std::string& what, double got, double want, double tol) {
    check(std::abs(got - want) <= tol, what, got, want);
}
double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }

/** Continuous-time prediction from the schematic values, all corners at fc. */
std::complex<double> analogResponse(double f, double fc, double resonance) {
    const std::complex<double> s(0.0, f);
    const auto stage = (s - fc) / (s + fc);
    std::complex<double> chain = 1.0;
    for (int i = 0; i < cal::kStages; ++i) chain *= stage;
    chain *= s / (s + cal::kWetHpHz);
    const auto fb = cal::resonanceLoopGain(resonance) / (1.0 + s / cal::kFeedbackLpHz);
    const auto wet = cal::kPhaserInGain * chain / (1.0 - fb * chain);
    return (cal::kDryGainPhase + cal::kWetGain * wet) * s / (s + cal::kMixHpHz);
}

EngineParams staticParams(double hz, double resonance, Oversampling os) {
    EngineParams p;
    for (auto& c : p.channel) {
        c.intensity = 0.0; c.shiftKnob = cal::hzToKnob(hz); c.resonance = resonance;
    }
    p.oversampling = os;
    return p;
}

/** Steady-state complex gain of the left channel with latency removed. */
std::complex<double> measure(PH830Engine& e, double fs, double f, double amp = 0.05) {
    const int settle = static_cast<int>(fs * 0.4);
    const int n = static_cast<int>(std::round(std::max(20.0, std::floor(f * 0.25)) * fs / f));
    std::complex<double> acc = 0.0;
    const double w = 2.0 * kPi * f / fs;
    for (int i = 0; i < settle + n; ++i) {
        const double x = amp * std::sin(w * i);
        double l = 0.0, r = 0.0;
        e.process(&x, &x, &l, &r, 1);
        if (i >= settle) acc += l * std::polar(1.0, -w * (i - e.latencySamples()));
    }
    return acc * 2.0 / (static_cast<double>(n) * amp) * std::complex<double>(0.0, 1.0);
}

void testCalibration() {
    near("knob centre = 1 kHz", cal::knobToHz(0.5), 1000.0, 0.5);
    const double marks[][2] = { { 0.0, 30 }, { 0.30, 100 }, { 0.41, 400 }, { 0.583, 2000 }, { 0.68, 4000 }, { 1.0, 10000 } };
    for (const auto& m : marks)
        near("panel mark " + std::to_string(static_cast<int>(m[1])) + " Hz (octaves)",
             std::log2(cal::knobToHz(m[0]) / m[1]), 0.0, 0.25);
    for (double hz : { 40.0, 300.0, 1000.0, 5000.0, 9000.0 })
        near("hz->knob->hz", cal::knobToHz(cal::hzToKnob(hz)) / hz, 1.0, 1.0e-6);
    near("EXT CV slope near centre, oct/V",
         std::log2(cal::knobToHz(0.5 + cal::kKnobPerVolt / 2) / cal::knobToHz(0.5 - cal::kKnobPerVolt / 2)), 1.0, 0.25);
    near("maximum loop gain", cal::resonanceLoopGain(1.0), 47.0 / 66.0, 1.0e-12);
}

void testStagesAndChain() {
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        EightStagePhaser ph;
        ph.prepare(fs);
        EightStagePhaser::Coeffs g {};
        g.fill(ph.toG(1000.0));
        ph.snapControls(g, 0.0);
        std::complex<double> acc = 0.0;
        const int settle = static_cast<int>(fs * 0.5), n = static_cast<int>(fs / 10.0);
        for (int i = 0; i < settle + n; ++i) {
            const double w = 2.0 * kPi * 1000.0 / fs;
            const double y = ph.process(0.1 * std::sin(w * i));
            if (i >= settle) acc += y * std::polar(1.0, -w * i);
        }
        acc *= std::complex<double>(0.0, 20.0 / n);
        // Service adjustment 3-2: 90 degrees per stage at 1 kHz, TP-1 and TP-5 in phase.
        near("8-stage magnitude at fc, fs=" + std::to_string(static_cast<int>(fs)), std::abs(acc), cal::kPhaserInGain, 0.005);
        near("8-stage phase at fc (deg)", std::arg(acc) * 180.0 / kPi, 0.0, 0.5);
    }
}

void testFrequencyResponse() {
    for (double fs : { 44100.0, 96000.0 })
        for (double res : { 0.0, 0.7, 1.0 })
            for (double f : { 100.0, 414.2, 700.0, 1000.0, 2414.2, 6000.0 }) {
                PH830Engine e;
                e.setParams(staticParams(1000.0, res, Oversampling::x4));
                e.prepare(fs);
                const auto got = measure(e, fs, f), want = analogResponse(f, 1000.0, res);
                near("response vs analog model, f=" + std::to_string(static_cast<int>(f)) + " res=" + std::to_string(res),
                     std::abs(got - want), 0.0, 0.04);
            }
    // Four notches where the chain has turned by 180, 540, 900 and 1260 degrees.
    for (int k = 1; k <= 7; k += 2) {
        const double f = 1000.0 / std::tan(k * kPi / 16.0);
        PH830Engine e;
        e.setParams(staticParams(1000.0, 0.0, Oversampling::x2));
        e.prepare(96000.0);
        const double d = db(std::abs(measure(e, 96000.0, f)));
        check(d < -18.0, "notch depth at " + std::to_string(f) + " Hz (dB)", d, -18.0);
    }
}

void testResonanceStability() {
    // The mixer op-amp itself may never exceed its rail. With oversampling, the band-limiting
    // FIR behind it can overshoot by at most the sum of its absolute coefficients.
    double firL1 = 0.0;
    for (int phase = 0; phase < 2; ++phase) {
        HalfbandStage<32> stage;
        for (int i = 0; i < 80; ++i)
            firL1 += std::abs(stage.downsample(i == 0 && phase == 0 ? 1.0 : 0.0, i == 0 && phase == 1 ? 1.0 : 0.0));
    }
    for (auto os : { Oversampling::x1, Oversampling::x2 })
    for (double fs : { 44100.0, 192000.0 }) {
        const double bound = cal::kClipLevel * (os == Oversampling::x1 ? 1.0 : firL1) + 1.0e-9;
        PH830Engine e;
        EngineParams p = staticParams(1000.0, 1.0, os);
        for (auto& c : p.channel) { c.intensity = 1.0; c.input = InputLevel::Minus20; }
        p.rateHz = 10.0; p.waveform = Waveform::Sawtooth; p.invertRight = true;
        e.setParams(p);
        e.prepare(fs);
        double peak = 0.0, tail = 0.0;
        unsigned s = 1;
        const int n = static_cast<int>(fs * 3);
        for (int i = 0; i < n; ++i) {
            s = s * 1664525u + 1013904223u;
            const double x = i < 2 * n / 3 ? static_cast<double>(s) / 2147483648.0 - 1.0 : 0.0;
            double l = 0, r = 0;
            e.process(&x, &x, &l, &r, 1);
            peak = std::max({ peak, std::abs(l), std::abs(r) });
            if (i > n - static_cast<int>(fs / 10)) tail = std::max({ tail, std::abs(l), std::abs(r) });
        }
        check(std::isfinite(peak) && peak <= bound, "bounded output, full resonance and overload, " + std::to_string(Oversampler::factor(os)) + "x", peak, bound);
        check(tail < 1.0e-5, "resonance decays to silence", tail, 1.0e-5);
    }
}

void testLfo() {
    const double rate = 6000.0;
    for (double hz : { 0.016, 1.0, 10.0 }) {
        Lfo lfo;
        lfo.prepare(rate);
        lfo.reset(0.0);
        const long ticks = std::lround(rate / hz * 3.25);
        double turns = 0.0, last = lfo.phase();
        for (long i = 0; i < ticks; ++i) {
            lfo.advance(hz);
            double d = lfo.phase() - last;
            if (d < -0.5) d += 1.0;
            turns += d; last = lfo.phase();
        }
        near("LFO cycles counted at " + std::to_string(hz) + " Hz", turns, 3.25, 1.0e-4);
    }
    Lfo lfo;
    double error = 0.0, sawError = 0.0;
    for (int i = 0; i < 1000; ++i) {
        const double p = i / 1000.0;
        error = std::max(error, std::abs(lfo.shape(p, 0.0, Waveform::Sine, ExtraWave::Off) + std::cos(2.0 * kPi * p)));
        sawError = std::max(sawError, std::abs(lfo.shape(p, 0.0, Waveform::Sawtooth, ExtraWave::Off)
                                               - (2.0 * p - 1.0)));
    }
    check(error < 0.12, "diode-shaped sine: largest deviation from a true sine", error, 0.12);
    near("sawtooth is one linear rising ramp per cycle", sawError, 0.0, 1.0e-9);
}

void testTriggerAndInverter() {
    Lfo a;
    a.prepare(6000.0);
    a.reset(0.10); a.trigger(TriggerMode::Original);
    near("trigger, rising half returns to 0 V rising", a.phase(), 0.25, 1.0e-12);
    a.reset(0.90); a.trigger(TriggerMode::Original);
    near("trigger, falling half returns to 0 V falling", a.phase(), 0.75, 1.0e-12);
    a.reset(0.90); a.trigger(TriggerMode::CycleStart);
    near("trigger, cycle start", a.phase(), 0.0, 1.0e-12);

    ModulationEngine m;
    m.prepare(6000.0);
    EngineParams p;
    p.invertRight = true; p.rateHz = 2.0;
    m.reset();
    double worst = 0.0;
    for (int i = 0; i < 6000; ++i) { const auto v = m.tick(p); worst = std::max(worst, std::abs(v[0] + v[1])); }
    near("right modulation is the exact inverse", worst, 0.0, 1.0e-12);
    p.remoteInvertOn = false;
    const auto v = m.tick(p);
    near("inverter remote restores polarity", v[0] - v[1], 0.0, 1.0e-12);
    p.cvRight = { true, 2.5 };
    std::array<double, 2> c {};
    for (int i = 0; i < 600; ++i) c = m.tick(p);
    near("EXT CV RIGHT replaces the LFO on one channel", c[1], 0.5, 1.0e-6);
}

std::vector<double> render(PH830Engine& e, int total, int block, double fs) {
    std::vector<double> out;
    std::vector<double> x(static_cast<std::size_t>(block)), l(x.size()), r(x.size());
    for (int pos = 0; pos < total; pos += block) {
        const int n = std::min(block, total - pos);
        for (int i = 0; i < n; ++i) x[static_cast<std::size_t>(i)] = 0.3 * std::sin(2.0 * kPi * 330.0 * (pos + i) / fs);
        e.process(x.data(), x.data(), l.data(), r.data(), n);
        out.insert(out.end(), l.begin(), l.begin() + n);
        out.insert(out.end(), r.begin(), r.begin() + n);
    }
    return out;
}

void testEngineBehaviour() {
    const double fs = 48000.0;
    {   // Channels are independent: silence on the right stays silence.
        PH830Engine e;
        e.setParams(staticParams(800.0, 1.0, Oversampling::x2));
        e.prepare(fs);
        double worst = 0.0;
        for (int i = 0; i < 9600; ++i) {
            const double x = std::sin(0.05 * i), z = 0.0;
            double l = 0, r = 0;
            e.process(&x, &z, &l, &r, 1);
            worst = std::max(worst, std::abs(r));
        }
        near("no cross-channel leakage", worst, 0.0, 0.0);
    }
    {   // Result does not depend on host block size.
        PH830Engine a, b;
        EngineParams p; p.rateHz = 5.0;
        for (auto* e : { &a, &b }) { e->setParams(p); e->prepare(fs); }
        const auto one = render(a, 4096, 4096, fs);
        double worst = 0.0;
        std::vector<double> l, r;
        for (int pos = 0; pos < 4096; ++pos) {
            const double x = 0.3 * std::sin(2.0 * kPi * 330.0 * pos / fs);
            double yl = 0, yr = 0;
            b.process(&x, &x, &yl, &yr, 1);
            worst = std::max(worst, std::abs(yl - one[static_cast<std::size_t>(pos)]));
        }
        near("block-size invariance", worst, 0.0, 1.0e-12);
    }
    for (auto os : { Oversampling::x1, Oversampling::x2, Oversampling::x4 }) {
        PH830Engine e;
        EngineParams p; p.oversampling = os; p.bypass = true;
        e.setParams(p); e.prepare(fs);
        int at = -1;
        for (int i = 0; i < 200; ++i) {
            const double x = i == 0 ? 1.0 : 0.0;
            double l = 0, r = 0;
            e.process(&x, &x, &l, &r, 1);
            if (l == 1.0) at = i;
        }
        near("bypass is bit-exact and delayed by the reported latency", at, e.latencySamples(), 0.0);
        p.bypass = false;
        for (auto& c : p.channel) c.phaseShift = false;     // NORMAL
        e.setParams(p); e.prepare(fs);
        const auto h = measure(e, fs, 1000.0);
        near("NORMAL: unity gain (dB)", db(std::abs(h)), 0.0, 0.05);
        near("NORMAL: latency-compensated phase (deg)", std::arg(h) * 180.0 / kPi, 0.0, 0.5);
    }
    const std::pair<InputLevel, double> levels[] = { { InputLevel::Minus20, 20.0 }, { InputLevel::Zero, 0.0 }, { InputLevel::Plus20, -20.2 } };
    for (const auto& lv : levels) {
        PH830Engine e;
        EngineParams p;
        for (auto& c : p.channel) { c.phaseShift = false; c.input = lv.first; }
        e.setParams(p); e.prepare(fs);
        near("input level gain (dB)", db(std::abs(measure(e, fs, 1000.0, 0.01))), lv.second, 0.1);
    }
    {   // Switches and knobs must not click.
        PH830Engine e;
        EngineParams p = staticParams(1000.0, 0.3, Oversampling::x2);
        e.setParams(p); e.prepare(fs);
        double last = 0.0, step = 0.0;
        for (int i = 0; i < 48000; ++i) {
            if (i % 4800 == 0 && i > 0) {
                auto& c = p.channel[0];
                c.phaseShift = !c.phaseShift;
                c.shiftKnob = c.shiftKnob > 0.5 ? 0.2 : 0.8;
                c.output = c.output == OutputLevel::Zero ? OutputLevel::Minus20 : OutputLevel::Zero;
                e.setParams(p);
            }
            const double x = 0.3 * std::sin(2.0 * kPi * 100.0 * i / fs);
            double l = 0, r = 0;
            e.process(&x, &x, &l, &r, 1);
            if (i > 2400) step = std::max(step, std::abs(l - last));
            last = l;
        }
        check(step < 0.03, "largest sample step while switching (100 Hz, 0.3)", step, 0.03);
    }
    {   // AUTHENTIC discards every extension.
        PH830Engine a, b;
        EngineParams p, q;
        q.ext.mix = true; q.ext.mixAmount = 0.2; q.ext.width = true; q.ext.widthAmount = 2.0;
        q.ext.noise = true; q.ext.noiseDb = -50.0; q.ext.tolerance = true; q.ext.wave = ExtraWave::Square;
        a.setParams(p); a.prepare(fs); b.setParams(q); b.prepare(fs);
        check(render(a, 4800, 480, fs) == render(b, 4800, 480, fs), "AUTHENTIC ignores extensions", 1, 1);
    }
    {   // Invalid input must not poison the filter state.
        PH830Engine e; e.prepare(fs);
        double x = std::numeric_limits<double>::quiet_NaN(), l = 0, r = 0;
        e.process(&x, &x, &l, &r, 1);
        x = 0.1;
        bool ok = true;
        for (int i = 0; i < 1000; ++i) { e.process(&x, &x, &l, &r, 1); ok = ok && std::isfinite(l) && std::isfinite(r); }
        check(ok, "recovers from NaN input", ok, 1);
    }
}

void testPerformance() {
    for (double fs : { 48000.0, 192000.0 }) {
        PH830Engine e;
        EngineParams p;
        for (auto& c : p.channel) { c.intensity = 1.0; c.resonance = 0.8; }
        e.setParams(p); e.prepare(fs);
        std::vector<double> l(512, 0.1), r(512, 0.1), a(512), b(512);
        auto run = [&](double seconds) {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < static_cast<int>(fs * seconds / 512); ++i) e.process(l.data(), r.data(), a.data(), b.data(), 512);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / seconds;
        };
        const double busy = run(4.0);
        std::fill(l.begin(), l.end(), 0.0); std::fill(r.begin(), r.end(), 0.0);
        run(4.0);                               // let the tails decay towards denormals
        const double silent = run(4.0);
        std::printf("       CPU at %.0f Hz, 2x: %.2f %% of one core; silence: %.2f %%\n", fs, busy * 100, silent * 100);
        check(silent < busy * 1.5 + 0.002, "no denormal slowdown", silent, busy * 1.5);
    }
}
} // namespace

int main() {
    testCalibration();
    testStagesAndChain();
    testFrequencyResponse();
    testResonanceStability();
    testLfo();
    testTriggerAndInverter();
    testEngineBehaviour();
    testPerformance();
    std::printf("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
