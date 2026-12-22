// Usage: polar83_stability [minutes]. Default 2; the release check uses 30.
#include "TestSupport.h"
#include <cstdlib>
using namespace polar; using namespace test;

int main(int argc, char** argv) {
    const double minutes = argc > 1 ? std::atof(argv[1]) : 2.0;
    {   // Random settings at every sample rate, extreme values included
        Random g(77); double worst = 0; int bad = 0;
        for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) {
            auto e = engine(fs);
            for (int round = 0; round < 40; ++round) {
                for (int i = 0; i < kNumParams; ++i) if (g.uni() < 0.5) e->setParam(i, static_cast<float>(g.uni() < 0.3 ? std::floor(g.uni() * 2) : g.uni()));
                e->setPlain(P::mode, g.uni() < 0.8 ? 2 : 1); e->setPlain(P::bypass, 0); e->setPlain(P::safety, 0); e->setPlain(P::outGain, 0);
                if (round % 7 == 3) e->trigger(PolarEngine::Trigger::Button);
                auto x = noise(fs, 0.25, round % 5 == 0 ? 4.0 : 0.5, static_cast<std::uint32_t>(round + 1));
                if (round == 11) { x[100] = std::nan(""); x[200] = INFINITY; }
                auto o = run(*e, x, x, 1 + static_cast<int>(g.uni() * 900));
                for (auto* s : { &o.l, &o.r }) for (double v : *s) { if (!std::isfinite(v)) ++bad; else worst = std::max(worst, std::abs(v)); }
            }
        }
        check(bad == 0, "no NaN or infinity in 240 random patches", bad);
        // Input is clamped to 16; master width 2 x spatial width 2 x rotation 1.41 can raise a pure side signal to 91.
        check(worst < 91, "raw level without safety stays within the arithmetic limit", worst);
    }
    {   // Maximum feedback everywhere, then silence: must decay
        auto e = engine(48000, [](PolarEngine& p) { allModules(p); p.setPlain(P::evOn, 0); p.setPlain(P::gfAmount, 0.95); p.setPlain(P::mxFeedback, 0.98); p.setPlain(P::pdFeedback, 0.95); p.setPlain(P::spCross, 0.9); p.setPlain(P::rsFeedback, 1); p.setPlain(P::rsResonance, 1); p.setPlain(P::rsDecay, 1); });
        auto x = noise(48000, 5, 0.5); auto a = run(*e, x, x); Signal z(48000 * 60, 0.0); auto o = run(*e, z, z);
        check(rms(o.l, 48000 * 55) < rms(a.l, 48000) * 0.3, "all feedback paths at maximum decay after the input stops, dB", db(rms(o.l, 48000 * 55) / rms(a.l, 48000)));
        check(peak(a.l) <= 0.9701 && peak(o.l) <= 0.9701, "limiter ceiling", peak(a.l));
    }
    {   // Long session with modulation, evolution and timeline
        auto e = engine(48000, [](PolarEngine& p) { allModules(p);
            for (auto [i, v] : { std::pair<int, double> { P::mxFeedback, 0.9 }, { P::gfAmount, 0.6 }, { P::rsDecay, 20 }, { P::evMutate, 1 }, { P::evComplex, 1 }, { P::evStable, 0.1 }, { P::evLength, 2 }, { P::tdOn, 1 }, { P::tdMode, 5 }, { P::sfHold, 1 }, { P::fzHold, 1 }, { P::fzMorph, 0.5 }, { P::l1Rate, 9 } }) p.setPlain(i, v);
            const int dst[] = { P::mxFreq, P::rsFreq, P::pdAmount, P::gfTime }; for (int r = 0; r < 4; ++r) { p.setPlain(P::m1Src + 3 * r, r + 1); p.setPlain(P::m1Dst + 3 * r, kDests.fromParam[static_cast<std::size_t>(dst[r])]); p.setPlain(P::m1Amt + 3 * r, 0.7); } });
        auto t = std::make_unique<Timeline>(); t->lane[0].param = P::mxTwist; t->lane[0].insert({ 0, 0, Curve::SmoothRandom, 1 }); t->lane[0].insert({ 1, 1 }); e->timeline.publish(*t);
        Random g(1); std::vector<double> l(512), r(512); double sum = 0, worst = 0, slowest = 0, total = 0, first = 0, lastRms = 0; bool finite = true; const long blocks = static_cast<long>(minutes * 60 * 48000 / 512);
        for (long b = 0; b < blocks; ++b) {
            for (std::size_t i = 0; i < 512; ++i) { l[i] = 0.2 * g.bi(); r[i] = 0.2 * g.bi(); }
            const auto t0 = std::chrono::steady_clock::now(); e->process(l.data(), r.data(), l.data(), r.data(), 512);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); total += s; slowest = std::max(slowest, s);
            double en = 0; for (std::size_t i = 0; i < 512; ++i) { finite &= std::isfinite(l[i]); sum += l[i]; en += l[i] * l[i]; worst = std::max(worst, std::abs(l[i])); }
            if (b < blocks / 10) first += en;
            if (b >= blocks - blocks / 10) lastRms += en;
        }
        const double seconds = static_cast<double>(blocks) * 512 / 48000, dc = sum / (static_cast<double>(blocks) * 512);
        std::printf("     %.1f min of audio, %.1f %% of real time on one core, slowest 512-block %.2f ms of 10.67\n", seconds / 60, 100 * total / seconds, slowest * 1000);
        check(finite && worst <= 0.9701, "long session: finite and under the ceiling", worst);
        check(std::abs(dc) < 0.001, "long session: no DC offset", dc);
        check(std::abs(10 * std::log10(lastRms / first)) < 6, "long session: level does not drift, dB", 10 * std::log10(lastRms / first));
        check(total / seconds < 0.5, "complete patch runs in real time (share of one core)", total / seconds);
    }
    return finish();
}
