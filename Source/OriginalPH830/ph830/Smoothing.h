#pragma once
#include <cmath>

namespace ph830 {

/** Linear ramp that lands exactly on its target. */
class LinearRamp {
public:
    void prepare(double sampleRate, double seconds) noexcept {
        length_ = static_cast<int>(sampleRate * seconds);
        if (length_ < 1) length_ = 1;
    }
    void snap(double v) noexcept { value_ = target_ = v; left_ = 0; }
    void set(double v) noexcept {
        if (v == target_) return;
        target_ = v; left_ = length_; step_ = (target_ - value_) / length_;
    }
    double next() noexcept {
        if (left_ > 0) { value_ += step_; if (--left_ == 0) value_ = target_; }
        return value_;
    }
    double value() const noexcept { return value_; }
private:
    double value_ = 0.0, target_ = 0.0, step_ = 0.0;
    int length_ = 1, left_ = 0;
};

/** One-pole low-pass used for control signals. */
class ControlLag {
public:
    void prepare(double rate, double tau) noexcept { a_ = 1.0 - std::exp(-1.0 / (rate * tau)); }
    void snap(double v) noexcept { y_ = v; }
    double next(double x) noexcept { y_ += a_ * (x - y_); return y_; }
private:
    double a_ = 1.0, y_ = 0.0;
};

/** First-order high-pass (topology-preserving transform). */
class OnePoleHighPass {
public:
    void prepare(double sampleRate, double hz) noexcept {
        const double g = std::tan(3.14159265358979323846 * hz / sampleRate);
        G_ = g / (1.0 + g);
    }
    void reset() noexcept { s_ = 0.0; }
    double process(double x) noexcept {
        const double lp = G_ * x + (1.0 - G_) * s_;
        s_ = 2.0 * lp - s_;
        return x - lp;
    }
private:
    double G_ = 0.0, s_ = 0.0;
};

} // namespace ph830
