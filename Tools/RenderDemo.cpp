// Synthesises test sounds and plays them through the factory presets.
// Usage: polar83_demo   (writes 24-bit WAV files into ./out)
#include "Engine/PolarEngine.h"
#include "Presets/FactoryPresets.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
using namespace polar;
static constexpr double fs = 48000, T = 2 * kPi;
using Sig = std::vector<double>;
struct St { Sig l, r; explicit St(double s = 0) : l(size_t(s * fs)), r(size_t(s * fs)) {} };
static double mtof(double m) { return 440 * std::exp2((m - 69) / 12); }
static Random R(12);
static void put(St& o, size_t i, double x, double pan) { if (i < o.l.size()) { o.l[i] += x * std::cos((pan + 1) * kPi / 4) * 1.2; o.r[i] += x * std::sin((pan + 1) * kPi / 4) * 1.2; } }

static void piano(St& o, double at, double note, double vel, double len = 6) {            // stiff strings + hammer
    const double f = mtof(note), B = 0.0004 * std::exp2((note - 60) / 14), pan = (note - 62) / 60; const size_t s = size_t(at * fs), n = size_t(len * fs);
    for (int k = 1; k < 26; ++k) { const double fk = k * f * std::sqrt(1 + B * k * k); if (fk > 15000) break;
        const double a = vel * 0.30 * std::sin(kPi * k / 7.6 + 0.2) / std::pow(k, 1.05 + 0.5 * (1 - vel)), d1 = 3.2 * std::exp2(-(note - 48) / 18) / (1 + 0.16 * k);
        for (int u = 0; u < 2; ++u) { const double w = T * fk * (1 + (u ? 0.00035 : -0.0003)) / fs, ph = R.uni() * T; for (size_t i = 0; i < n && s + i < o.l.size(); ++i) { const double t = i / fs; const double e = (0.72 * std::exp(-t / d1 * 2.2) + 0.28 * std::exp(-t / d1 * 0.55)) * std::min(1.0, t / 0.0018) * std::min(1.0, (len - t) / 0.15); put(o, s + i, a * 0.5 * e * std::sin(w * i + ph), pan + (u ? 0.18 : -0.18)); } } }
    double lp = 0; for (size_t i = 0; i < size_t(0.05 * fs); ++i) { lp += 0.18 * (R.bi() - lp); put(o, s + i, vel * 0.35 * lp * std::exp(-double(i) / fs / 0.008), pan); }
}
static void tine(St& o, double at, double note, double vel, double len) {                 // electric piano, FM
    const double f = mtof(note); const size_t s = size_t(at * fs); for (size_t i = 0; i < size_t(len * fs); ++i) { const double t = i / fs, rel = std::min(1.0, (len - t) / 0.12), e = std::exp(-t * 0.9) * std::min(1.0, t / 0.002) * rel;
        const double x = std::sin(T * f * t + (0.9 * vel * std::exp(-t * 1.6)) * std::sin(T * f * t)) + 0.35 * vel * std::exp(-t * 7) * std::sin(T * f * 14 * t); put(o, s + i, vel * 0.16 * e * std::tanh(1.3 * x), (note - 62) / 50); }
}
static void pluck(St& o, double at, double note, double vel, double len) {                // Karplus-Strong guitar
    const double f = mtof(note), per = fs / f - 0.5; const int n = int(per); const double fr = per - n; Sig d(size_t(n + 2)); double lp = 0; for (auto& x : d) { lp += 0.45 * (R.bi() - lp); x = lp; } const Sig ex = d; const int c = n / 6; for (int i = 0; i < n + 2; ++i) d[size_t(i)] -= 0.8 * ex[size_t((i + c) % (n + 2))];
    size_t p = 0; double z = 0, ap = 0; const size_t s = size_t(at * fs); const size_t N = d.size(); double prev = 0; (void)ap;
    for (size_t i = 0; i < size_t(len * fs); ++i) { const double a = d[p], b = d[(p + 1) % N], x = a + (1 - fr) * (b - a); z = 0.5 * (x + prev); prev = x; d[p] = 0.9975 * z; p = (p + 1) % N; put(o, s + i, vel * 1.3 * x * std::min(1.0, (len - i / fs) / 0.05), 0.15 * std::sin(note)); }
}
static void kick(St& o, double at, double v = 1) { const size_t s = size_t(at * fs); double ph = 0; for (size_t i = 0; i < size_t(0.45 * fs); ++i) { const double t = i / fs; ph += (47 + 150 * std::exp(-t * 38)) / fs; put(o, s + i, v * (0.62 * std::exp(-t * 8.5) * std::sin(T * ph) + 0.15 * std::exp(-t * 400) * R.bi()), 0); } }
static void snare(St& o, double at, double v = 1) { const size_t s = size_t(at * fs); double hp = 0, x1 = 0; for (size_t i = 0; i < size_t(0.3 * fs); ++i) { const double t = i / fs, n = R.bi(); hp = 0.86 * (hp + n - x1); x1 = n; put(o, s + i, v * (0.24 * std::exp(-t * 17) * hp + 0.24 * std::exp(-t * 24) * (std::sin(T * 186 * t) + 0.6 * std::sin(T * 331 * t))), 0.05); } }
static void hat(St& o, double at, double v, double dec) { const size_t s = size_t(at * fs); double hp = 0, x1 = 0; for (size_t i = 0; i < size_t(dec * 5 * fs); ++i) { const double t = i / fs; double q = 0; for (double f : { 3170., 4210., 5430., 6790., 8230., 9150. }) q += std::sin(T * f * t) > 0 ? .16 : -.16; const double n = 0.5 * R.bi() + q; hp = 0.6 * (hp + n - x1); x1 = n; put(o, s + i, v * 0.15 * std::exp(-t / dec) * hp, 0.3); } }
static void bass(St& o, double at, double note, double len, double v = 1) { const double f = mtof(note); const size_t s = size_t(at * fs); double a = 0, b = 0; for (size_t i = 0; i < size_t(len * fs); ++i) { const double t = i / fs, p = wrap01(f * t); const double c = 0.03 + 0.12 * std::exp(-t * 9); a += c * ((2 * p - 1) - a); b += c * (a - b); put(o, s + i, v * 0.55 * b * std::min(1.0, t / 0.003) * std::min(1.0, (len - t) / 0.02), 0); } }
static void metal(St& o, double at, double v) { const size_t s = size_t(at * fs); for (int k = 0; k < 22; ++k) { const double f = 210 * std::pow(k + 1.0, 1.23) * (1 + 0.05 * R.bi()), d = 0.5 / (1 + 0.14 * k), ph = R.uni() * T, pan = 0.5 * R.bi(); for (size_t i = 0; i < size_t(1.6 * fs); ++i) { const double t = i / fs; put(o, s + i, v * 0.085 * std::exp(-t / d) * std::sin(T * f * t + ph), pan); } } for (size_t i = 0; i < size_t(0.03 * fs); ++i) put(o, s + i, v * 0.4 * std::exp(-double(i) / fs / 0.004) * R.bi(), 0); }
static void voice(St& o, double at, double note, double len, int vowel, int to) {          // glottal pulses through gliding formants
    static const double F[4][4] = { { 730, 1090, 2440, 3300 }, { 300, 870, 2240, 3200 }, { 530, 1840, 2480, 3350 }, { 270, 2290, 3010, 3600 } }, A[4] = { 1, .55, .28, .16 }, BW[4] = { 80, 95, 130, 180 };
    double y1[4] {}, y2[4] {}, ph = 0, br = 0; const size_t s = size_t(at * fs); for (size_t i = 0; i < size_t(len * fs); ++i) { const double t = i / fs, g = smoothstep((t / len - 0.3) / 0.4), f = mtof(note - 0.6 * std::exp(-t * 14)) * (1 + 0.011 * std::sin(T * 5.3 * t) * std::min(1.0, t / 0.7) + 0.0015 * R.bi()); ph = wrap01(ph + f / fs);
        const double gl = ph < 0.55 ? std::sin(kPi * ph / 0.55) * std::sin(kPi * ph / 0.55) : 0; const double dg = gl - br; br = gl; const double ex = dg * 9 + 0.012 * R.bi() * (0.4 + gl); double sum = 0;
        for (int k = 0; k < 4; ++k) { const double fc = lerp(F[vowel][k], F[to][k], g), r = std::exp(-kPi * BW[k] / fs), y = (1 - r) * ex * 6 + 2 * r * std::cos(T * fc / fs) * y1[k] - r * r * y2[k]; y2[k] = y1[k]; y1[k] = y; sum += A[k] * y; }
        put(o, s + i, 0.42 * sum * std::min(1.0, t / 0.09) * std::min(1.0, (len - t) / 0.2), 0); } }

static St groove(double len) { St o(len); const double b = 60.0 / 100; for (double t = 0; t < len - 0.5; t += 4 * b) { for (double k : { 0., 1.5, 2.5 }) kick(o, t + k * b); for (double k : { 1., 3. }) snare(o, t + k * b); snare(o, t + 3.75 * b, .35); for (int h = 0; h < 8; ++h) hat(o, t + h * b / 2, h % 2 ? .9 : .6, h == 7 ? .12 : .035); const double n[] = { 33, 33, 36, 40, 38 }, a[] = { 0, 1.5, 2, 2.5, 3.5 }; for (int k = 0; k < 5; ++k) bass(o, t + a[k] * b, n[k], b * .45); } return o; }
static St chords(double len, bool ep) { St o(len); const std::vector<std::vector<double>> c { { 45, 60, 64, 67, 71 }, { 41, 57, 60, 64, 67 }, { 48, 55, 59, 64, 67 }, { 43, 59, 62, 65, 69 } }; int k = 0; const double d = ep ? 2.4 : 4.0; for (double t = 0; t < len - 1; t += d, ++k) for (size_t n = 0; n < 5; ++n) { if (ep) tine(o, t + 0.012 * n, c[size_t(k % 4)][n], .8, std::min(d + .1, len - t)); else piano(o, t + 0.018 * n, c[size_t(k % 4)][n], n ? .55 : .7, std::min(6.0, len - t)); } return o; }
static St guitar(double len) { St o(len); const double c[4][6] = { { 45, 52, 57, 60, 64, 60 }, { 41, 53, 57, 60, 65, 60 }, { 48, 52, 55, 60, 64, 60 }, { 43, 50, 55, 59, 62, 59 } }; int k = 0; for (double t = 0; t < len - .5; t += 0.24, ++k) pluck(o, t, c[(k / 12) % 4][k % 6], k % 6 ? .5 : .7, std::min(2.6, len - t)); return o; }
static St sing(double len) { St o(len); const double n[] = { 57, 60, 59, 55, 57, 52 }, d[] = { 1.9, 1.5, 1.4, 2.0, 1.7, 2.3 }; const int v[] = { 0, 1, 2, 0, 1, 0 }, w[] = { 1, 2, 0, 1, 3, 1 }; double t = .1; for (int k = 0; t + d[k % 6] < len; ++k) { voice(o, t, n[k % 6], d[k % 6], v[k % 6], w[k % 6]); t += d[k % 6] + (k % 3 == 2 ? .5 : .05); } return o; }
static St wind(double len) { St o(len); double a = 0, b = 0, c = 0; for (size_t i = 0; i < o.l.size(); ++i) { const double t = i / fs, g = .55 + .25 * std::sin(T * .21 * t) + .2 * std::sin(T * .083 * t + 1); const double n = R.bi(), m = R.bi(); a += .12 * (n - a); b += .12 * (m - b); c += .01 * (n - c); const double e = std::min({ 1.0, t / .3, (len - t) / .5 }) * g; o.l[i] = e * (.45 * a + .8 * c); o.r[i] = e * (.45 * b + .8 * c); } return o; }

struct Item { const char* preset; const char* file; St src; double dry, len; bool host; };
static void wav(const std::string& f, const St& s) { FILE* o = std::fopen(f.c_str(), "wb"); const uint32_t n = uint32_t(s.l.size() * 6), r = 48000, br = r * 6, rs = n + 36, f16 = 16; const uint16_t pcm = 1, ch = 2, ba = 6, bits = 24; std::fwrite("RIFF", 1, 4, o); std::fwrite(&rs, 4, 1, o); std::fwrite("WAVEfmt ", 1, 8, o); std::fwrite(&f16, 4, 1, o); std::fwrite(&pcm, 2, 1, o); std::fwrite(&ch, 2, 1, o); std::fwrite(&r, 4, 1, o); std::fwrite(&br, 4, 1, o); std::fwrite(&ba, 2, 1, o); std::fwrite(&bits, 2, 1, o); std::fwrite("data", 1, 4, o); std::fwrite(&n, 4, 1, o); for (size_t i = 0; i < s.l.size(); ++i) for (double x : { s.l[i], s.r[i] }) { const int32_t v = int32_t(std::lrint(std::clamp(x, -1., 1.) * 8388607)); std::fwrite(&v, 3, 1, o); } std::fclose(o); }
static double loud(const St& s, size_t a, size_t b) { std::vector<double> e; const size_t w = size_t(.4 * fs); for (size_t i = a; i + w <= b; i += w / 2) { double q = 0; for (size_t k = i; k < i + w; ++k) q += s.l[k] * s.l[k] + s.r[k] * s.r[k]; e.push_back(q / w / 2); } std::sort(e.rbegin(), e.rend()); double q = 0; const size_t n = std::max<size_t>(1, e.size() / 3); for (size_t i = 0; i < n; ++i) q += e[i]; return 10 * std::log10(q / n + 1e-12); }
int main() {
    std::filesystem::create_directories("out");
    St hit(1.7), hit2(1.7); metal(hit, 0, 1); { kick(hit2, 0); metal(hit2, 0, .8); piano(hit2, 0, 33, .9, 1.6); }
    std::vector<Item> v; auto add = [&](const char* p, const char* f, St s, double d, double l, bool h = false) { v.push_back({ p, f, std::move(s), d, l, h }); };
    add("Slow Mono Swirl", "01 Umjereno - Elektricni klavir - Slow Mono Swirl", chords(16, true), 4.8, 18);
    add("Twelve Stage Velvet", "02 Umjereno - Gitara - Twelve Stage Velvet", guitar(15), 2.9, 17);
    add("Tempo Steps", "03 Srednje - Ritam - Tempo Steps", groove(14.4), 4.8, 16, true);
    add("Ghost Choir", "04 Srednje - Glas - Ghost Choir", sing(15), 5.0, 20);
    add("Piano to Orchestra", "05 Jako - Klavir - Piano to Orchestra", chords(40, false), 4, 46);
    add("Struck Cathedral", "06 Jako - Jedan udarac - Struck Cathedral", hit, 1.7, 32);
    add("Turbine Hall", "07 Vrlo jako - Sum vjetra - Turbine Hall", wind(26), 4, 31);
    add("Thirty Second Collapse", "08 Ekstremno - Klavir - Thirty Second Collapse", chords(30, false), 4, 37);
    add("Random Machine", "09 Ekstremno - Ritam - Random Machine", groove(19.2), 4.8, 22, true);
    add("Phase Meltdown", "10 Super ekstremno - Ritam - Phase Meltdown", groove(19.2), 4.8, 25, true);
    add("Black Hole", "11 Super ekstremno - Jedan udarac - Black Hole", hit2, 1.7, 40);
    St all;
    for (auto& it : v) {
        const FactoryPreset* f = nullptr; for (const auto& q : factoryPresets()) if (!std::strcmp(q.name, it.preset)) f = &q; if (!f) return 1;
        auto e = std::make_unique<PolarEngine>(); applyPreset(*f, [&](int i, double x) { e->setPlain(i, x); }); e->setPlain(P::oversample, 2); e->timeline.publish(presetTimeline(*f)); e->prepare(fs);
        double pk = 0; for (size_t i = 0; i < it.src.l.size(); ++i) pk = std::max({ pk, std::abs(it.src.l[i]), std::abs(it.src.r[i]) }); for (auto* s : { &it.src.l, &it.src.r }) for (auto& x : *s) x *= .6 / pk;
        const size_t lat = size_t(e->latency()), n = size_t(it.len * fs); St in(it.len + .01); std::copy(it.src.l.begin(), it.src.l.end(), in.l.begin()); std::copy(it.src.r.begin(), it.src.r.end(), in.r.begin()); St o(it.len + .01);
        if (std::strstr(f->description, "START")) e->trigger(PolarEngine::Trigger::Button);
        for (size_t i = 0; i < in.l.size(); i += 256) { HostInfo h; h.bpm = 100; if (it.host) { h.playing = h.hasPosition = true; h.beats = i / fs * 100 / 60; } e->setHost(h); e->process(&in.l[i], &in.r[i], &o.l[i], &o.r[i], int(std::min<size_t>(256, in.l.size() - i))); }
        const size_t d = size_t(it.dry * fs), gap = size_t(.7 * fs), fade = size_t(3 * fs); St y; auto each = [&](Sig& a, const Sig& s, const Sig& w) { for (size_t i = 0; i < d; ++i) a.push_back(s[i] * std::min(1.0, double(d - i) / (.06 * fs))); a.insert(a.end(), gap, 0.0); for (size_t i = 0; i < n; ++i) a.push_back(w[i + lat] * std::min(1.0, double(n - i) / fade)); }; each(y.l, in.l, o.l); each(y.r, in.r, o.r);
        { const double a0 = loud(y, 0, d), b0 = loud(y, d + gap, y.l.size()), m = std::pow(10, std::clamp(a0 - b0, -6., 5.) / 20); for (auto* q : { &y.l, &y.r }) for (size_t i = d + gap; i < y.l.size(); ++i) (*q)[i] *= m; }
        const double ld = loud(y, 0, d), lw = loud(y, d + gap, y.l.size()); double p = 0; for (size_t i = 0; i < y.l.size(); ++i) p = std::max({ p, std::abs(y.l[i]), std::abs(y.r[i]) });
        const double g = std::min(.84 / p, std::pow(10, (-17 - std::max(ld, lw)) / 20)); for (auto* s : { &y.l, &y.r }) for (auto& x : *s) x *= g;
        double step = 0; for (size_t i = d + gap + 1; i < y.l.size(); ++i) step = std::max(step, std::abs(y.l[i] - y.l[i - 1]));
        std::printf("%-26s dry %6.1f wet %6.1f dB  gain %+5.1f  peak %.2f  max step %.2f  len %.1f\n", it.preset, ld, lw, 20 * std::log10(g), p * g, step, y.l.size() / fs);
        wav(std::string("out/") + it.file + ".wav", y); all.l.insert(all.l.end(), y.l.begin(), y.l.end()); all.r.insert(all.r.end(), y.r.begin(), y.r.end()); all.l.insert(all.l.end(), size_t(1.2 * fs), 0.0); all.r.insert(all.r.end(), size_t(1.2 * fs), 0.0);
    }
    wav("out/POLAR 83 Demo - od umjerenog do super ekstremnog.wav", all);
}
