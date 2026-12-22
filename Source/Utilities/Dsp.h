// Small building blocks shared by all modules. Standard C++17 only.
#pragma once
#include "ph830/Platform.h"
#include "ph830/Smoothing.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace polar {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr int kMaxTick = 128;          // largest control tick in samples

using ph830::LinearRamp;

/** Control-tick length: about 0.7 ms at every supported sample rate. */
inline int tickFor(double fs) noexcept { return fs > 100000.0 ? 128 : (fs > 50000.0 ? 64 : 32); }

inline double clamp01(double x) noexcept { return std::clamp(x, 0.0, 1.0); }
inline double lerp(double a, double b, double t) noexcept { return a + (b - a) * t; }
inline double smoothstep(double t) noexcept { t = clamp01(t); return t * t * (3.0 - 2.0 * t); }
inline double wrap01(double x) noexcept { x -= std::floor(x); return x >= 1.0 ? 0.0 : x; }
inline double dbToGain(double db) noexcept { return std::pow(10.0, db / 20.0); }

/** Linear up to `knee`, then bends smoothly and never exceeds knee + span. */
inline double softLimit(double x, double knee = 1.5, double span = 1.5) noexcept {
    const double a = std::abs(x);
    if (a <= knee) return x;
    const double y = knee + span * std::tanh((a - knee) / span);
    return x < 0.0 ? -y : y;
}

/** Deterministic generator: equal seeds give equal "random" behaviour on every platform. */
class Random {
public:
    explicit Random(std::uint32_t seed = 0x9E3779B9u) noexcept { setSeed(seed); }
    void setSeed(std::uint32_t s) noexcept { s_ = s * 2654435761u + 0x9E3779B9u; if (s_ == 0) s_ = 1u; for (int i = 0; i < 4; ++i) next(); }
    std::uint32_t next() noexcept { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return s_; }
    double uni() noexcept { return next() / 4294967296.0; }          // 0..1
    double bi() noexcept { return 2.0 * uni() - 1.0; }               // -1..1
private:
    std::uint32_t s_ = 1u;
};

/** Stateless noise in -1..1, used where a random curve must repeat exactly. */
inline double hashNoise(std::uint32_t a, std::uint32_t b) noexcept {
    std::uint32_t h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return h / 2147483648.0 - 1.0;
}

/** Integer delay used to keep parallel and bypassed paths time-aligned. */
class AlignDelay {
public:
    static constexpr int kSize = 256;         // must exceed twice the oversampler latency
    void setDelay(int d) noexcept { delay_ = std::clamp(d, 0, kSize - 1); }
    void reset() noexcept { buf_.fill(0.0); pos_ = 0; }
    double process(double x) noexcept {
        buf_[static_cast<std::size_t>(pos_)] = x;
        const double y = buf_[static_cast<std::size_t>((pos_ - delay_) & (kSize - 1))];
        pos_ = (pos_ + 1) & (kSize - 1);
        return y;
    }
private:
    std::array<double, kSize> buf_ {};
    int pos_ = 0, delay_ = 0;
};

/** Fractional delay line; memory is allocated in prepare() only. */
class DelayLine {
public:
    void prepare(int maxSamples) {
        int size = 16;
        while (size < maxSamples + 4) size *= 2;
        buf_.assign(static_cast<std::size_t>(size), 0.0);
        mask_ = size - 1; pos_ = 0;
    }
    void reset() noexcept { std::fill(buf_.begin(), buf_.end(), 0.0); }
    void write(double x) noexcept { buf_[static_cast<std::size_t>(pos_)] = x; pos_ = (pos_ + 1) & mask_; }
    /** delay = 1 returns the sample written last. Linear interpolation keeps the gain <= 1. */
    double read(double delay) const noexcept {
        delay = std::clamp(delay, 1.0, static_cast<double>(mask_ - 2));
        const int i = static_cast<int>(delay);
        const double f = delay - i;
        const double a = buf_[static_cast<std::size_t>((pos_ - i) & mask_)];
        const double b = buf_[static_cast<std::size_t>((pos_ - i - 1) & mask_)];
        return a + f * (b - a);
    }
private:
    std::vector<double> buf_;
    int mask_ = 0, pos_ = 0;
};

/** One-pole low-pass / high-pass pair with gain <= 1, for use inside feedback loops. */
class LoopFilter {
public:
    static double coeff(double hz, double fs) noexcept {
        const double g = std::tan(kPi * std::min(hz, 0.45 * fs) / fs);
        return g / (1.0 + g);
    }
    void reset() noexcept { lp_ = hp_ = 0.0; }
    double process(double x, double gLow, double gHigh) noexcept {
        double v = gHigh * (x - lp_); double y = v + lp_; lp_ = y + v;      // removes highs
        v = gLow * (y - hp_); const double low = v + hp_; hp_ = low + v;    // removes lows
        return y - low;
    }
private:
    double lp_ = 0.0, hp_ = 0.0;
};

/** First-order all-pass in normalised-lattice form.
        y  = k x + c s        H(z) = (k + z^-1) / (1 + k z^-1)
        s' = c x - k s        k^2 + c^2 = 1
    The update is a rotation, so signal plus state energy is conserved for ANY sequence of
    coefficients. This is what allows audio-rate and random modulation without blow-ups. */
struct AllPassCoeff { double k = 1.0, c = 0.0; };          // k = 1: plain wire
inline AllPassCoeff allPassFor(double hz, double fs) noexcept {
    const double t = std::tan(kPi * std::clamp(hz, 10.0, 0.45 * fs) / fs);
    const double k = (t - 1.0) / (t + 1.0);
    return { k, std::sqrt(1.0 - k * k) };
}

/** Single-producer / single-consumer triple buffer: lock-free, and the reader never copies. */
template <typename T>
class Mailbox {
public:
    /** Producer thread only. */
    void publish(const T& v) {
        slots_[back_] = v;
        back_ = state_.exchange(back_ | kFresh, std::memory_order_acq_rel) & 3u;
    }
    /** Consumer thread only. Returns true when a new value was picked up. */
    bool update() noexcept {
        if ((state_.load(std::memory_order_relaxed) & kFresh) == 0) return false;
        front_ = state_.exchange(front_, std::memory_order_acq_rel) & 3u;
        return true;
    }
    const T& get() const noexcept { return slots_[front_]; }
private:
    static constexpr unsigned kFresh = 4u;
    std::vector<T> slots_ = std::vector<T>(3);
    unsigned back_ = 0, front_ = 1;
    std::atomic<unsigned> state_ { 2u };
};

} // namespace polar
