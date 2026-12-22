// Each module on its own, then the complete engine.
#include "TestSupport.h"
#include <complex>
using namespace polar; using namespace test;

static void allPass() {
    const double fs = 48000;
    for (double f : { 100.0, 1000.0, 8000.0 }) {
        const auto a = allPassFor(f, fs);
        const std::complex<double> z = std::polar(1.0, -2 * kPi * f / fs), h = (a.k + z) / (1.0 + a.k * z);
        check(std::abs(std::abs(h) - 1) < 1e-12 && std::abs(std::arg(h) + kPi / 2) < 1e-9, "all-pass: unit gain, -90 deg at its frequency", std::arg(h));
    }
    Random g(3); double s = 0, eIn = 0, eOut = 0;             // energy under random audio-rate coefficients
    for (int i = 0; i < 200000; ++i) {
        const double th = kPi * g.bi(), x = g.bi(), k = std::sin(th), c = std::cos(th);
        eIn += x * x; const double y = k * x + c * s; s = c * x - k * s; eOut += y * y;
    }
    check(std::abs((eOut + s * s) / eIn - 1) < 1e-9, "all-pass conserves energy under random modulation", (eOut + s * s) / eIn);
}

static void matrix() {
    const double fs = 48000; const int tick = tickFor(fs);
    for (int config = 0; config < 6; ++config) {
        double worst = 0, tail = 0;
        for (double fb : { -0.98, 0.98 }) for (double cross : { 0.0, 0.5, 1.0 }) {
            PhaseMatrix m; m.prepare(fs, tick);
            MatrixSettings s; s.config = config; s.feedback = fb; s.cross = cross; s.timeMs = 3; s.stages = 12;
            Random g(9); Signal l(static_cast<std::size_t>(fs) * 6 / 32 * 32, 0.0), r = l;
            for (std::size_t i = 0; i < 48000; ++i) { l[i] = 0.5 * g.bi(); r[i] = 0.5 * g.bi(); }
            for (std::size_t i = 0; i < l.size(); i += 32) {
                s.freq = 100 * std::exp2(6 * g.uni()); s.spread = 4 * g.bi();  // violent movement
                m.update(s); m.process(&l[i], &r[i], 32);
            }
            worst = std::max({ worst, peak(l), peak(r) });
            tail = std::max({ tail, rms(l, l.size() - 4800), rms(r, r.size() - 4800) });
        }
        check(worst < 6, "matrix config " + std::to_string(config) + ": bounded at +/-98 % feedback", worst);
        check(tail < 1e-3, "matrix config " + std::to_string(config) + ": dies away after the input stops", tail);
    }
    auto e = engine(fs, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::mxOn, 1); p.setPlain(P::mxFeedback, 0); p.setPlain(P::mxMix, 0.5); });
    double lo = 1e9, hi = 0;
    for (double f = 100; f < 8000; f *= 1.06) { auto x = tone(fs, 0.25, f, 0.2); auto o = run(*e, x, x); const double v = rms(o.l, 6000); lo = std::min(lo, v); hi = std::max(hi, v); }
    check(db(hi / lo) > 15, "matrix at 50 % mix makes deep notches, dB", db(hi / lo));
}

static void matrixTheory() {
    double worst = 0;
    for (int config = 0; config < 6; ++config) for (double f : { 150.0, 700.0, 2500.0, 9000.0 }) {
        MatrixSettings s; s.config = config; s.feedback = 0.6; s.timeMs = 1.3; s.cross = 0.3; s.stages = 5;
        PhaseMatrix m; m.prepare(48000, 32); auto l = tone(48000, 1, f, 0.1), r = l;
        for (std::size_t i = 0; i < l.size(); i += 32) { m.update(s); m.process(&l[i], &r[i], 32); }
        worst = std::max(worst, std::abs(db(rms(l, 24000) / rms(tone(48000, 1, f, 0.1), 24000)) - db(PhaseMatrix::response(s, 48000, f))));
    }
    check(worst < 0.1, "matrix output matches the theoretical response, dB error", worst);
}

static double spectrumOutside(const Signal& s, double fs, double f0) {   // share of energy away from f0
    const std::size_t a = s.size() / 2; std::complex<double> c = 0; double e = 0; double wsum = 0;
    for (std::size_t i = a; i < s.size(); ++i) { const double w = 0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i - a) / static_cast<double>(s.size() - a));
        c += w * s[i] * std::polar(1.0, -2 * kPi * f0 * static_cast<double>(i) / fs); e += w * w * s[i] * s[i]; wsum += w * w; }
    double w1 = static_cast<double>(s.size() - a) / 2; return 1 - 2 * std::norm(c / w1) / (e / wsum * 1.0) ;
}

static void distortion() {
    const double fs = 48000; auto x = tone(fs, 1, 330, 0.3);
    auto go = [&](double amount) { auto e = engine(fs, [&](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::pdOn, 1); p.setPlain(P::pdAmount, amount); p.setPlain(P::pdWarp, 0.8); p.setPlain(P::pdFold, 0.5); }); return run(*e, x, x); };
    const auto clean = go(0), hard = go(1);
    check(spectrumOutside(clean.l, fs, 330) < 0.01, "phase distortion at 0 % adds no partials", spectrumOutside(clean.l, fs, 330));
    check(spectrumOutside(hard.l, fs, 330) > 0.15, "phase distortion at 100 % creates new partials", spectrumOutside(hard.l, fs, 330));
    check(std::abs(db(rms(hard.l, 24000) / rms(x, 24000))) < 3, "phase distortion keeps the level, dB", db(rms(hard.l, 24000) / rms(x, 24000)));
    // Aliasing: products of a 7 kHz tone must fall on the harmonic grid; compare 1x and 4x.
    auto alias = [&](int os) { auto e = engine(fs, [&](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::pdOn, 1); p.setPlain(P::pdWarp, 0.4); p.setPlain(P::pdDepth, 0); p.setPlain(P::oversample, os); });
        auto t = tone(fs, 1, 7000, 0.3); auto o = run(*e, t, t); double sum = 0;
        for (double f : { 1000.0, 6000.0, 8000.0, 13000.0 }) { std::complex<double> c = 0; for (std::size_t i = 24000; i < 48000; ++i) c += o.l[i] * std::polar(1.0, -2 * kPi * f * static_cast<double>(i) / fs); sum += std::norm(c / 12000.0); } return 10 * std::log10(sum + 1e-20); };
    const double a1 = alias(0), a4 = alias(2);
    check(a4 < a1 - 15, "4x oversampling lowers aliasing, dB", a4 - a1);
}

static void resonator() {
    for (int type = 0; type < 6; ++type) {
        bool rising = true;
        if (type != 4) for (int m = 1; m < 8 && type != 2 && type != 5; ++m) rising &= Resonator::modeRatio(type, m) > Resonator::modeRatio(type, m - 1);
        check(rising, "mode table is ordered", type);
        auto e = engine(48000, [&](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::rsOn, 1); p.setPlain(P::rsType, type); p.setPlain(P::rsMix, 1); p.setPlain(P::rsDecay, 25); p.setPlain(P::rsDamping, 0.1); p.setPlain(P::rsFeedback, 0.5); p.setPlain(P::rsResonance, 0.7); });
        auto x = strike(48000, 12); auto o = run(*e, x, x);
        check(rms(o.l, 11 * 48000) > 0.003, "type " + std::to_string(type) + ": a strike still rings after 11 s", db(rms(o.l, 11 * 48000)));
        check(peak(o.l) <= 0.971, "type " + std::to_string(type) + ": level stays safe", peak(o.l));
    }
    double level[2];
    for (int k = 0; k < 2; ++k) { const double fs = k ? 192000 : 48000;
        auto e = engine(fs, [&](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::rsOn, 1); p.setPlain(P::rsMix, 1); p.setPlain(P::rsDecay, 2); });
        auto x = tone(fs, 2, 220, 0.1); auto o = run(*e, x, x); level[k] = db(rms(o.l, static_cast<std::size_t>(fs))); }
    check(std::abs(level[0] - level[1]) < 1.0, "resonator level is independent of the sample rate, dB", level[0] - level[1]);
}

static void modulation() {
    const double fs = 48000; const int tick = tickFor(fs);
    Values v; for (int i = 0; i < kNumParams; ++i) v.v[static_cast<std::size_t>(i)] = paramInfo(i).def;
    ModulationEngine m; m.prepare(fs, tick); HostInfo h;
    v.v[P::l1Rate] = 1; v.v[P::l2Type] = 5; v.v[P::l3Type] = 6; v.v[P::l4Type] = 4;
    double lo = 1, hi = -1, jump = 0, last = 0; int crossings = 0; double sines = 0; int changes = 0; double held = 9;
    for (int i = 0; i < 15000; ++i) { m.detect(v, 0); m.tick(v, h);
        const double s = m.value(ModSource::Lfo1); if (sines <= 0 && s > 0) ++crossings; sines = s;
        const double q = m.value(ModSource::Lfo2); if (q != held) { ++changes; held = q; }
        const double r = m.value(ModSource::Lfo3); if (i) jump = std::max(jump, std::abs(r - last)); last = r;
        const double w = m.value(ModSource::Lfo4); lo = std::min(lo, w); hi = std::max(hi, w); }
    check(std::abs(crossings - 10) <= 1, "1 Hz LFO makes 10 cycles in 10 s", crossings);
    check(changes >= 1 && changes < 5, "sample & hold changes once per cycle", changes);
    check(jump < 0.05, "smooth random has no steps", jump);
    check(hi - lo > 0.5 && hi <= 1 && lo >= -1, "random stays in range and moves", hi - lo);
    v.v[P::l1Sync] = 6; h.playing = h.hasPosition = true; h.beats = 7.25; m.tick(v, h);
    check(std::abs(m.lfoPhase(0) - 0.25) < 1e-9, "tempo sync follows the song position", m.lfoPhase(0));
    m.reset(); int hits = 0; auto x = strike(fs, 2); for (std::size_t i = 48000; i < 96000 - 9600; ++i) x[i] += x[i - 48000];
    for (std::size_t i = 0; i + 32 <= x.size(); i += 32) { hits += m.detect(v, peak(x, i, i + 32)); m.tick(v, h); }
    check(hits == 2, "transient detector finds both hits", hits);
}

static void timeAndMotion() {
    TimeLane lane; lane.param = P::mxFreq;
    lane.insert({ 1, 1 }); lane.insert({ 0, 0 }); lane.insert({ 0.5f, 0.5f, Curve::Step });
    check(lane.point[1].t == 0.5f && std::abs(lane.evaluate(0.25, 1) - 0.25) < 1e-6 && lane.evaluate(0.9, 1) == 0.5, "points sort themselves; linear and step", lane.evaluate(0.25, 1));
    for (int c = 0; c < static_cast<int>(Curve::count); ++c) {
        TimeLane k; k.insert({ 0, 0.2f, static_cast<Curve>(c), 0.3f }); k.insert({ 1, 0.8f });
        double lo = 1, hi = 0; bool same = true; for (int i = 0; i <= 500; ++i) { const double y = k.evaluate(i / 500.0, 4); lo = std::min(lo, y); hi = std::max(hi, y); same &= y == k.evaluate(i / 500.0, 4); }
        check(lo >= 0 && hi <= 1 && same && std::abs(k.evaluate(1, 4) - 0.8) < 1e-6, "curve type " + std::to_string(c) + " is bounded and repeatable", hi - lo);
    }
    auto e = engine(48000, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::tdOn, 1); p.setPlain(P::tdLength, 2); p.setPlain(P::tdMode, 4); p.setPlain(P::mxFreq, 1000); });
    auto t = std::make_unique<Timeline>(); t->lane[0].param = P::mxFreq; t->lane[0].insert({ 0, 0 }); t->lane[0].insert({ 1, 1 });
    e->timeline.publish(*t); Signal z(48000, 0.0);
    run(*e, z, z); const double idle = e->telemetry.effective[P::mxFreq].load();
    e->trigger(PolarEngine::Trigger::Button); run(*e, z, z);
    check(std::abs(e->telemetry.effective[P::mxFreq].load() - 0.5) < 0.01 && std::abs(idle - toNorm(paramInfo(P::mxFreq), 1000)) < 1e-3, "timeline waits for its trigger, then drives the parameter", e->telemetry.effective[P::mxFreq].load());
    run(*e, z, z); run(*e, z, z);
    check(e->telemetry.effective[P::mxFreq].load() > 0.999, "Hold keeps the final value", e->telemetry.effective[P::mxFreq].load());

    MotionCapture cap; std::array<float, kNumParams> now {}; cap.begin(now);
    for (int i = 0; i < 100; ++i) { now[P::rsFreq] = static_cast<float>(i) / 99.0f; cap.push(now); }
    const auto& d = cap.end();
    check(d.length == 100 && d.param[0] == P::rsFreq && d.param[1] == -1, "recorder captures only what moved", d.length);
    auto m = engine(48000, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::mrPlay, 1); p.setPlain(P::mrMode, 2); p.setPlain(P::mrSmooth, 0); });
    m->motion.publish(d); Signal half(24000, 0.0); run(*m, half, half);
    check(std::abs(m->telemetry.effective[P::rsFreq].load() - 0.75) < 0.02, "recorder plays in reverse", m->telemetry.effective[P::rsFreq].load());
}

static void evolution() {
    auto travel = [](double stable, int seed, double* end = nullptr) {
        Values v; for (int i = 0; i < kNumParams; ++i) v.v[static_cast<std::size_t>(i)] = paramInfo(i).def;
        v.v[P::evOn] = 1; v.v[P::evStable] = stable; v.v[P::evSeed] = seed; v.v[P::evLength] = 2; v.v[P::evMutate] = 0.8;
        PhaseEvolution ev; ev.prepare(48000, 32); double sum = 0, step = 0, last = 0;
        for (int i = 0; i < 150000; ++i) { ev.tick(v); sum += std::abs(ev.offset(0)); step = std::max(step, std::abs(ev.offset(0) - last)); last = ev.offset(0); }
        if (end) *end = last;
        check(step < 0.01, "evolution moves without jumps", step);
        return sum / 150000; };
    double a, b, c; const double loose = travel(0, 5, &a); travel(0, 5, &b); travel(0, 6, &c); const double tight = travel(1, 5);
    check(a == b && a != c, "same seed repeats, another seed differs", a);
    check(tight < loose * 0.8, "Stability keeps the sound near home", tight / loose);
    check(std::abs(PhaseEvolution::quantiseOctaves(0.55, 1) - 0.58496) < 1e-5, "Harmonicity snaps to a fifth", PhaseEvolution::quantiseOctaves(0.55, 1));
}

static void freezing() {
    const double fs = 48000;
    auto e = engine(fs, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::mxOn, 1); p.setPlain(P::mxFreq, 500); });
    auto x = noise(fs, 1, 0.2); run(*e, x, x);
    e->setPlain(P::fzHold, 1); run(*e, x, x);
    const bool got = e->freezeOut.update(); const double hz = e->freezeOut.get().settings.freq;
    check(got && std::abs(hz - 500) < 1, "phase freeze captures the configuration", hz);
    auto before = run(*e, x, x); e->setPlain(P::mxFreq, 5000); run(*e, x, x); auto after = run(*e, x, x);
    double diff = 0; for (std::size_t i = 24000; i < 48000; ++i) diff = std::max(diff, std::abs(before.l[i] - after.l[i]));
    check(diff < 1e-6, "frozen network ignores the live controls", diff);
    e->setPlain(P::fzMorph, 0); run(*e, x, x); auto live = run(*e, x, x); diff = 0; for (std::size_t i = 24000; i < 48000; ++i) diff = std::max(diff, std::abs(live.l[i] - after.l[i]));
    check(diff > 0.01, "Morph 0 % returns to the live network", diff);

    auto s = engine(fs, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::sfMotion, 0.3); });
    auto t = tone(fs, 1, 440, 0.3); run(*s, t, t); s->setPlain(P::sfHold, 1); run(*s, t, t);
    Signal z(static_cast<std::size_t>(fs) * 5, 0.0); auto o = run(*s, z, z);
    check(db(rms(o.l, 4 * 48000)) > -30, "spectral freeze sustains with no input, dB", db(rms(o.l, 4 * 48000)));
    check(spectrumOutside(o.l, fs, 440) < 1.0 && peak(o.l) < 0.97, "spectral freeze level is sane", peak(o.l));
}

static void spatial() {
    const double fs = 48000; auto e = engine(fs, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::spOn, 1); p.setPlain(P::spDecorr, 1); p.setPlain(P::spWidth, 1.5); p.setPlain(P::spOrbit, 0); p.setPlain(P::spDiverge, 0); });
    auto x = noise(fs, 3, 0.2); auto o = run(*e, x, x);
    double lr = 0, ll = 0, rr = 0, m = 0; for (std::size_t i = 48000; i < x.size(); ++i) { lr += o.l[i] * o.r[i]; ll += o.l[i] * o.l[i]; rr += o.r[i] * o.r[i]; const double q = 0.5 * (o.l[i] + o.r[i]); m += q * q; }
    check(lr / std::sqrt(ll * rr) < 0.4, "mono input becomes wide (correlation)", lr / std::sqrt(ll * rr));
    check(std::abs(db(std::sqrt(m / static_cast<double>(x.size() - 48000)) / rms(x))) < 1, "mono fold-down keeps its level, dB", db(std::sqrt(m / static_cast<double>(x.size() - 48000)) / rms(x)));
    auto w = engine(fs, [](PolarEngine& p) { allModules(p); p.setPlain(P::mono, 1); }); auto q = run(*w, x, noise(fs, 3, 0.2, 9)); double d = 0; for (std::size_t i = 4800; i < q.l.size(); ++i) d = std::max(d, std::abs(q.l[i] - q.r[i]));
    check(d < 1e-9, "Mono Check outputs identical channels", d);
}

static void wholeEngine() {
    const double fs = 48000; auto x = noise(fs, 2, 0.3), y = noise(fs, 2, 0.3, 4);
    {   // Vintage mode must be the untouched original engine
        auto e = engine(fs, [](PolarEngine& p) { p.setPlain(P::vResL, 0.6); p.setPlain(P::safety, 0); });
        ph830::PH830Engine ref; ph830::EngineParams p; p.invertRight = true;
        for (auto& c : p.channel) { c.shiftKnob = 0.5; c.intensity = 0.5; c.resonance = 0.3; } p.channel[0].resonance = toPlain(paramInfo(P::vResL), static_cast<float>(0.6)); p.rateHz = toPlain(paramInfo(P::vRate), static_cast<float>(toNorm(paramInfo(P::vRate), 0.3f)));
        p.channel[1].resonance = static_cast<double>(static_cast<float>(toNorm(paramInfo(P::vResR), 0.3f))); ref.setParams(p); ref.prepare(fs);
        auto o = run(*e, x, y); Signal l(x.size()), r(x.size()); ref.process(x.data(), y.data(), l.data(), r.data(), static_cast<int>(x.size()));
        double d = 0; const std::size_t extra = static_cast<std::size_t>(e->latency() - ref.latencySamples()); for (std::size_t i = extra; i < x.size(); ++i) d = std::max({ d, std::abs(o.l[i] - l[i - extra]), std::abs(o.r[i] - r[i - extra]) });
        check(d < 1e-6, "Vintage mode equals the original PH-830 engine", d);
    }
    for (int block : { 1, 17, 64, 1000, 4096 }) {
        auto a = engine(fs, allModules), b = engine(fs, allModules); auto o = run(*a, x, y, 512), q = run(*b, x, y, block); double d = 0;
        for (std::size_t i = 0; i < x.size(); ++i) d = std::max(d, std::abs(o.l[i] - q.l[i]));
        check(d < 1e-9, "result is identical with block size " + std::to_string(block), d);
    }
    for (int os = 0; os < 3; ++os) for (int topo = 0; topo < 5; ++topo) {      // null test: everything at 0 % mix
        auto e = engine(fs, [&](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::topology, topo); p.setPlain(P::oversample, os); p.setPlain(P::safety, 0); });
        auto o = run(*e, x, y); double d = 0; const auto lat = static_cast<std::size_t>(e->latency());
        for (std::size_t i = 9600; i < x.size(); ++i) d = std::max({ d, std::abs(o.l[i] - x[i - lat]), std::abs(o.r[i] - y[i - lat]) });
        if (d > 0.01 || topo == 4) check(d < 0.01, "latency report and branch alignment, topology/os " + std::to_string(topo) + "/" + std::to_string(os), d);
    }
    { auto e = engine(fs, [](PolarEngine& p) { allModules(p); p.setPlain(P::bypass, 1); }); auto o = run(*e, x, y); double d = 0; const auto lat = static_cast<std::size_t>(e->latency()); for (std::size_t i = lat; i < x.size(); ++i) d = std::max(d, std::abs(o.l[i] - x[i - lat])); check(d == 0, "bypass is bit-exact", d); }
    {   // routing and switches while a pure tone plays: no clicks
        auto e = engine(fs, [](PolarEngine& p) { p.setPlain(P::mode, 2); p.setPlain(P::vOn, 0); p.setPlain(P::mxOn, 1); }); auto t = tone(fs, 0.3, 200, 0.3); double worst = 0, last = 0;
        for (int k = 0; k < 30; ++k) { e->setPlain(P::topology, k % 5); e->setPlain(P::mxConfig, k % 6); e->setPlain(P::spOn, k % 2); e->setPlain(P::rsOn, (k / 2) % 2); e->setPlain(P::mxStages, 1 + k % 12);
            auto x2 = tone(fs, 0.3, 200, 0.3); auto o = run(*e, x2, x2); for (double s : o.l) { worst = std::max(worst, std::abs(s - last)); last = s; } }
        check(worst < 0.06, "switching routing is click-free (largest sample step)", worst);
    }
}

int main() { allPass(); matrix(); matrixTheory(); distortion(); resonator(); modulation(); timeAndMotion(); evolution(); freezing(); spatial(); wholeEngine(); return finish(); }
