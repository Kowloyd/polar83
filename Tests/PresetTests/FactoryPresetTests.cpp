// Renders every factory preset and checks that it does what its description promises.
#include "TestSupport.h"
#include "Presets/FactoryPresets.h"
#include <set>
#include <cstring>
using namespace polar; using namespace test;

static std::unique_ptr<PolarEngine> load(const FactoryPreset& f, double fs = 48000) {
    auto e = std::make_unique<PolarEngine>();
    applyPreset(f, [&](int i, double x) { e->setPlain(i, x); });
    e->timeline.publish(presetTimeline(f));
    e->prepare(fs);
    return e;
}
static const FactoryPreset& find(const char* n) { for (const auto& p : factoryPresets()) if (std::strcmp(p.name, n) == 0) return p; std::abort(); }

int main() {
    std::set<std::string> names; std::set<std::string> cats; bool inRange = true;
    for (const auto& p : factoryPresets()) {
        names.insert(p.name); cats.insert(p.category);
        for (const auto& [i, x] : p.values) { const auto k = paramInfo(i); if (x < k.min - 1e-6 || x > k.max + 1e-6) { inRange = false; std::printf("     %s: %s = %g\n", p.name, k.id, x); } }
        for (const auto& l : p.lanes) for (const auto& q : l.points) { const auto k = paramInfo(l.param); if (q.value < k.min - 1e-6 || q.value > k.max + 1e-6) { inRange = false; std::printf("     %s: lane %s = %g\n", p.name, k.id, q.value); } }
    }
    check(names.size() == factoryPresets().size(), "preset names are unique", static_cast<double>(names.size()));
    check(cats.size() == 10, "all ten categories are filled", static_cast<double>(cats.size()));
    check(inRange, "all preset values are inside parameter ranges");

    const double fs = 48000; Random g(2);
    Signal x(static_cast<std::size_t>(fs * 6)), y(x.size());                 // chord plus hits plus some noise
    for (std::size_t i = 0; i < x.size(); ++i) { const double t = static_cast<double>(i) / fs, e = std::exp(-1.5 * std::fmod(t, 2.0));
        double s = 0; for (double f : { 130.8, 164.8, 196.0, 392.0, 1046.5 }) s += std::sin(2 * kPi * f * t); x[i] = 0.09 * e * s + 0.15 * std::exp(-60 * std::fmod(t, 2.0)) * g.bi() + 0.01 * g.bi(); y[i] = x[i]; }
    for (const auto& p : factoryPresets()) {
        auto e = load(p); if (std::strstr(p.description, "START")) e->trigger(PolarEngine::Trigger::Button);
        if (std::strstr(p.name, "Frozen")) { run(*e, x, y); e->setPlain(P::sfHold, 1); }
        auto o = run(*e, x, y); const auto lat = static_cast<std::size_t>(e->latency()); double d = 0; std::size_t n = 0;
        for (std::size_t i = lat; i < x.size(); ++i, ++n) { const double q = o.l[i] - x[i - lat]; d += q * q; }
        const double level = db(rms(o.l) / rms(x)), change = db(std::sqrt(d / static_cast<double>(n)) / rms(x));
        const bool slowStart = std::strcmp(p.name, "Thirty Second Collapse") == 0;
        std::printf("     %-24s level %+5.1f dB  change %+5.1f dB  peak %.2f\n", p.name, level, change, peak(o.l));
        check(level > -9 && level < 9 && change > (slowStart ? -40 : -20) && peak(o.l) <= 0.971, std::string(p.name) + ": audible, balanced, safe", level);
    }

    // The five use cases of the specification
    auto brightness = [](const Signal& s, std::size_t a, std::size_t b) { double d = 0, e = 0; for (std::size_t i = a + 1; i < b; ++i) { d += (s[i] - s[i - 1]) * (s[i] - s[i - 1]); e += s[i] * s[i]; } return std::sqrt(d / (e + 1e-30)); };
    const auto sec = [&](double t) { return static_cast<std::size_t>(t * fs); };
    { auto e = load(find("Struck Cathedral")); auto h = strike(fs, 30); auto o = run(*e, h, h);
      check(db(rms(o.l, sec(19), sec(21)) / rms(o.l, sec(1), sec(3))) > -30 && rms(o.l, sec(24), sec(26)) > 0.001, "use case 1: a strike is still alive after 20-25 s, dB", db(rms(o.l, sec(24), sec(26)))); }
    { auto e = load(find("Piano to Orchestra")); Signal h(sec(40)); for (std::size_t i = 0; i < h.size(); ++i) { const double t = std::fmod(static_cast<double>(i) / fs, 4.0); h[i] = 0.2 * std::exp(-t) * (std::sin(2 * kPi * 261.6 * t) + std::sin(2 * kPi * 329.6 * t)); } auto o = run(*e, h, h);
      auto corr = [&](std::size_t a, std::size_t b) { double lr = 0, ll = 0, rr = 0; for (std::size_t i = a; i < b; ++i) { lr += o.l[i] * o.r[i]; ll += o.l[i] * o.l[i]; rr += o.r[i] * o.r[i]; } return lr / std::sqrt(ll * rr); };
      check(corr(sec(36), sec(40)) < corr(sec(0), sec(4)) - 0.15, "use case 2: the piano widens over time (correlation change)", corr(sec(36), sec(40)) - corr(sec(0), sec(4))); }
    { auto e = load(find("Noise Becomes Drone")); e->trigger(PolarEngine::Trigger::Button); auto h = noise(fs, 62, 0.15); auto o = run(*e, h, h);
      check(brightness(o.l, sec(55), sec(62)) < 0.35 * brightness(o.l, sec(0), sec(3)), "use case 3: noise condenses into a deep drone (brightness ratio)", brightness(o.l, sec(55), sec(62)) / brightness(o.l, sec(0), sec(3))); }
    { auto e = load(find("Ghost Choir")); Signal h(sec(4), 0.0); for (std::size_t i = 0; i < sec(2); ++i) { double s = 0; for (int k = 1; k < 14; ++k) s += std::sin(2 * kPi * 196 * k * static_cast<double>(i) / fs) / k; h[i] = 0.12 * s; } auto o = run(*e, h, h);
      check(db(rms(o.l, sec(2.2), sec(2.8)) / rms(o.l, sec(1), sec(2))) > -30, "use case 4: the voice leaves layers behind, dB", db(rms(o.l, sec(2.2), sec(2.8)) / rms(o.l, sec(1), sec(2)))); }
    { auto e = load(find("One Sound, One Scene")); auto h = strike(fs, 60); auto o = run(*e, h, h); const double late = db(rms(o.l, sec(50), sec(58)));
      check(late > -60, "use case 5: one hit is still a texture after 50-58 s, dBFS", late); }
    return finish();
}
