#pragma once
#include "Engine/PolarEngine.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

namespace test {
inline int failures = 0, checks = 0;
inline void check(bool ok, const std::string& what, double got = 0.0) {
    ++checks; if (!ok) ++failures;
    std::printf("[%s] %s (%.6g)\n", ok ? " ok " : "FAIL", what.c_str(), got);
}
inline int finish() { std::printf("\n%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }

using Signal = std::vector<double>;
struct Stereo { Signal l, r; };

inline double peak(const Signal& s, std::size_t from = 0, std::size_t to = ~std::size_t { 0 }) {
    double p = 0; for (std::size_t i = from; i < std::min(to, s.size()); ++i) p = std::max(p, std::isfinite(s[i]) ? std::abs(s[i]) : 1.0e9); return p;
}
inline double rms(const Signal& s, std::size_t from = 0, std::size_t to = ~std::size_t { 0 }) {
    double e = 0; std::size_t n = 0; for (std::size_t i = from; i < std::min(to, s.size()); ++i, ++n) e += s[i] * s[i]; return n ? std::sqrt(e / static_cast<double>(n)) : 0;
}
inline double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }

inline std::unique_ptr<polar::PolarEngine> engine(double fs, const std::function<void(polar::PolarEngine&)>& setup = {}) {
    auto e = std::make_unique<polar::PolarEngine>();
    if (setup) setup(*e);
    e->prepare(fs);
    return e;
}
inline Stereo run(polar::PolarEngine& e, const Signal& l, const Signal& r, int block = 512) {
    Stereo o { Signal(l.size()), Signal(l.size()) };
    for (std::size_t i = 0; i < l.size(); i += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min(l.size() - i, static_cast<std::size_t>(block)));
        e.process(&l[i], &r[i], &o.l[i], &o.r[i], n);
    }
    return o;
}
inline Signal noise(double fs, double seconds, double level, std::uint32_t seed = 1) {
    polar::Random g(seed); Signal s(static_cast<std::size_t>(fs * seconds)); for (auto& x : s) x = level * g.bi(); return s;
}
inline Signal strike(double fs, double seconds, double level = 0.7) {
    polar::Random g(5); Signal s(static_cast<std::size_t>(fs * seconds), 0.0);
    for (std::size_t i = 0; i < std::min(s.size(), static_cast<std::size_t>(fs * 0.2)); ++i) s[i] = level * std::exp(-static_cast<double>(i) / (0.02 * fs)) * g.bi();
    return s;
}
inline Signal tone(double fs, double seconds, double hz, double level) {
    Signal s(static_cast<std::size_t>(fs * seconds)); for (std::size_t i = 0; i < s.size(); ++i) s[i] = level * std::sin(2 * polar::kPi * hz * static_cast<double>(i) / fs); return s;
}
/** Everything on, in Experimental mode. */
inline void allModules(polar::PolarEngine& e) {
    using namespace polar;
    e.setPlain(P::mode, 2);
    for (int p : { P::mxOn, P::pdOn, P::rsOn, P::spOn, P::evOn }) e.setPlain(p, 1);
}
} // namespace test
