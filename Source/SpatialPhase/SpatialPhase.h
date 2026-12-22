#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Stereo phase processor: divergent all-pass movement, cross-feedback, M/S width with
    decorrelation, energy-preserving rotation, and mono bass for safe fold-down. */
class SpatialPhase {
public:
    void prepare(double fs, int tick) {
        fs_ = fs; tick_ = tick;
        for (auto& d : delay_) d.prepare(static_cast<int>(fs * 0.02));
        reset();
    }
    void reset() noexcept {
        for (auto& d : delay_) d.reset();
        for (auto& f : loop_) f.reset();
        for (auto& c : st_) c.fill(0.0);
        decorr_.fill(0.0); bass_ = 0.0; snap_ = true;
    }

    void update(const Values& v) noexcept {
        const double rate = v[P::spRate] * tick_ / fs_;
        orbit_ = wrap01(orbit_ + rate);
        moveL_ = wrap01(moveL_ + rate * (1.0 + v[P::spAsym]));       // Asymmetric Mod: unequal speeds
        moveR_ = wrap01(moveR_ + rate * (1.0 - 0.618 * v[P::spAsym]));
        const double angle = kPi * v[P::spRotate] + v[P::spOrbit] * 0.5 * kPi * std::sin(2.0 * kPi * orbit_);
        const double dv = v[P::spDiverge];
        Target t;
        t.cos = std::cos(angle); t.sin = std::sin(angle);
        t.width = v[P::spWidth]; t.decorr = v[P::spDecorr]; t.cross = v[P::spCross];
        t.sign = v.on(P::spInvert) ? -1.0 : 1.0; t.diverge = std::min(1.0, 4.0 * dv);
        t.ap[0] = allPassFor(900.0 * std::exp2(dv * (1.5 + 1.5 * std::sin(2.0 * kPi * moveL_))), fs_).k;
        t.ap[1] = allPassFor(900.0 * std::exp2(-dv * (1.5 + 1.5 * std::sin(2.0 * kPi * moveR_ + 1.0))), fs_).k;
        gBass_ = LoopFilter::coeff(v[P::spBass], fs_);
        gLow_ = LoopFilter::coeff(60.0, fs_); gHigh_ = LoopFilter::coeff(9000.0, fs_);
        if (snap_) { now_ = t; snap_ = false; }
        auto step = [this](double a, double b) { return (b - a) / tick_; };
        inc_ = { step(now_.cos, t.cos), step(now_.sin, t.sin), step(now_.width, t.width), step(now_.decorr, t.decorr),
                 step(now_.cross, t.cross), step(now_.sign, t.sign), step(now_.diverge, t.diverge),
                 { step(now_.ap[0], t.ap[0]), step(now_.ap[1], t.ap[1]) } };
    }

    void process(double* l, double* r, int n) noexcept {
        const double dl = 0.0071 * fs_, dr = 0.0093 * fs_;
        for (int i = 0; i < n; ++i) {
            advance();
            // Cross-feedback: each side hears the delayed other side; loop gain is cross < 0.9.
            double a = softLimit(l[i] * (1.0 - 0.3 * now_.cross) + now_.cross * loop_[1].process(delay_[1].read(dr), gLow_, gHigh_));
            double b = softLimit(r[i] * (1.0 - 0.3 * now_.cross) + now_.cross * loop_[0].process(delay_[0].read(dl), gLow_, gHigh_));
            delay_[0].write(a); delay_[1].write(b);

            a += now_.diverge * (chain(st_[0], now_.ap[0], a) - a);
            b += now_.diverge * (chain(st_[1], now_.ap[1], b) - b);

            const double x = now_.cos * a - now_.sin * b, y = now_.sin * a + now_.cos * b;
            const double m = 0.5 * (x + y);
            double s = 0.5 * (x - y);
            double w = m;                                             // all-passed mid feeds the side
            static constexpr double k[4] = { -0.93, -0.72, 0.35, -0.41 };
            for (std::size_t q = 0; q < 4; ++q) {
                const double c = kC[q], o = k[q] * w + c * decorr_[q];
                decorr_[q] = c * w - k[q] * decorr_[q]; w = o;
            }
            s = now_.width * (s + 0.7 * now_.decorr * w);
            const double h = gBass_ * (s - bass_), low = h + bass_; bass_ = low + h;
            s -= low;                                                 // side signal has no deep bass
            l[i] = m + s;
            r[i] = now_.sign * (m - s);
        }
    }

private:
    struct Target { double cos = 1, sin = 0, width = 1, decorr = 0, cross = 0, sign = 1, diverge = 0; std::array<double, 2> ap {}; };
    static constexpr double kC[4] = { 0.36755951898978215, 0.6939740629158989, 0.9367496997597597, 0.9120855223059855 };
    void advance() noexcept {
        now_.cos += inc_.cos; now_.sin += inc_.sin; now_.width += inc_.width; now_.decorr += inc_.decorr;
        now_.cross += inc_.cross; now_.sign += inc_.sign; now_.diverge += inc_.diverge;
        now_.ap[0] += inc_.ap[0]; now_.ap[1] += inc_.ap[1];
    }
    static double chain(std::array<double, 4>& s, double k, double x) noexcept {
        const double c = std::sqrt(std::max(0.0, 1.0 - k * k));
        for (auto& z : s) { const double o = k * x + c * z; z = c * x - k * z; x = o; }
        return x;
    }
    double fs_ = 48000; int tick_ = 32;
    double orbit_ = 0, moveL_ = 0, moveR_ = 0, gBass_ = 0, gLow_ = 0, gHigh_ = 1, bass_ = 0;
    bool snap_ = true;
    Target now_, inc_;
    std::array<DelayLine, 2> delay_;
    std::array<LoopFilter, 2> loop_ {};
    std::array<std::array<double, 4>, 2> st_ {};
    std::array<double, 4> decorr_ {};
};

} // namespace polar
