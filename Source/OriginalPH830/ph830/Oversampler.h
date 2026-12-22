#pragma once
#include "Parameters.h"
#include <array>
#include <cmath>
#include <cstddef>

namespace ph830 {

/** Linear-phase half-band FIR of length 4K-1 used for one 2x up/down step.
    Round-trip delay is exactly 2K-1 samples at the lower rate. */
template <int K>
class HalfbandStage {
public:
    static constexpr int kLatency = 2 * K - 1;

    HalfbandStage() { design(); reset(); }

    void reset() noexcept {
        up_.fill(0.0); even_.fill(0.0); odd_.fill(0.0);
        pUp_ = pDown_ = 0;
    }

    void upsample(double x, double& y0, double& y1) noexcept {
        push(up_, pUp_, x);
        const double* h = up_.data() + pUp_;   // h[j] = x[m - j]
        double acc = 0.0;
        for (int j = 0; j < K; ++j)
            acc += taps_[static_cast<std::size_t>(j)] * (h[j] + h[2 * K - 1 - j]);
        y0 = 2.0 * acc;
        y1 = h[K - 1];
    }

    double downsample(double x0, double x1) noexcept {
        const int p = pDown_;
        push(even_, pDown_, x0);
        int q = p;
        push(odd_, q, x1);
        const double* e = even_.data() + pDown_;
        const double* o = odd_.data() + pDown_;
        double acc = 0.0;
        for (int j = 0; j < K; ++j)
            acc += taps_[static_cast<std::size_t>(j)] * (e[j] + e[2 * K - 1 - j]);
        return acc + 0.5 * o[K];
    }

private:
    using History = std::array<double, static_cast<std::size_t>(4 * K)>;

    // Newest sample first, stored twice so that a contiguous window is always available.
    static void push(History& h, int& pos, double x) noexcept {
        pos = (pos == 0) ? 2 * K - 1 : pos - 1;
        h[static_cast<std::size_t>(pos)] = x;
        h[static_cast<std::size_t>(pos + 2 * K)] = x;
    }

    static double besselI0(double x) noexcept {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
        return sum;
    }

    void design() noexcept {
        constexpr double pi = 3.14159265358979323846, beta = 8.0;
        const int c = 2 * K - 1;
        double sum = 0.0;
        for (int j = 0; j < K; ++j) {
            const int d = 2 * j - c;                       // always odd
            const double r = static_cast<double>(d) / c;
            const double w = besselI0(beta * std::sqrt(1.0 - r * r)) / besselI0(beta);
            const double v = std::sin(pi * d / 2.0) / (pi * d) * w;
            taps_[static_cast<std::size_t>(j)] = v;
            sum += 2.0 * v;
        }
        for (auto& t : taps_) t *= 0.5 / sum;              // unity gain at DC
    }

    std::array<double, static_cast<std::size_t>(K)> taps_ {};
    History up_ {}, even_ {}, odd_ {};
    int pUp_ = 0, pDown_ = 0;
};

/** 1x / 2x / 4x wrapper around a per-sample callable. */
class Oversampler {
public:
    using Outer = HalfbandStage<32>;   // 127 taps, flat to 20 kHz at 44.1 kHz
    using Inner = HalfbandStage<6>;    // 23 taps

    static constexpr int factor(Oversampling os) noexcept {
        return os == Oversampling::x1 ? 1 : (os == Oversampling::x2 ? 2 : 4);
    }
    /** Latency in base-rate samples; always an integer. */
    static constexpr int latency(Oversampling os) noexcept {
        if (os == Oversampling::x1) return 0;
        if (os == Oversampling::x2) return Outer::kLatency;
        return Outer::kLatency + (Inner::kLatency + 1) / 2;
    }
    static constexpr int kMaxLatency = Outer::kLatency + (Inner::kLatency + 1) / 2;

    void setMode(Oversampling os) noexcept { mode_ = os; reset(); }
    void reset() noexcept { outer_.reset(); inner_.reset(); pad_ = 0.0; }

    template <typename Fn>
    double process(double x, Fn&& fn) noexcept {
        if (mode_ == Oversampling::x1) return fn(x);
        double a = 0.0, b = 0.0;
        outer_.upsample(x, a, b);
        if (mode_ == Oversampling::x2) {
            const double ya = fn(a);
            const double yb = fn(b);
            return outer_.downsample(ya, yb);
        }
        const double ya = innerStep(a, fn);
        const double yb = innerStep(b, fn);
        // One extra 2x-rate sample makes the total delay a whole number of base samples.
        const double delayed = pad_;
        pad_ = yb;
        return outer_.downsample(delayed, ya);
    }

private:
    template <typename Fn>
    double innerStep(double x, Fn& fn) noexcept {
        double a = 0.0, b = 0.0;
        inner_.upsample(x, a, b);
        const double ya = fn(a);
        const double yb = fn(b);
        return inner_.downsample(ya, yb);
    }

    Oversampling mode_ = Oversampling::x1;
    Outer outer_;
    Inner inner_;
    double pad_ = 0.0;
};

} // namespace ph830
