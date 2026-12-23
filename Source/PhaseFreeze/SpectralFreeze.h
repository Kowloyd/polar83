#pragma once
#include "Parameters/Params.h"

namespace polar {

/** A frozen sound: magnitudes per bin, plus the sample rate they were taken at. */
struct Spectrum {
    static constexpr int kBins = 2049;
    std::array<std::array<float, kBins>, 2> mag {};
    double sampleRate = 48000;
    bool valid = false;
};

/** Spectral Audio Freeze: captures the magnitude spectrum of the last input and sustains it.
    Independent from Phase Freeze. The capture can be read and restored, so presets keep it. */
class SpectralFreeze {
public:
    static constexpr int kOrder = 12, kSize = 1 << kOrder, kHop = kSize / 4, kBins = Spectrum::kBins;
    static_assert(kBins == kSize / 2 + 1);
    void prepare(double fs);
    void reset() noexcept;
    void update(const Values& v) noexcept;
    /** Uses a stored sound. If Hold is still off, its next switch-on keeps this sound. */
    void restore(const Spectrum&) noexcept;
    /** True once after each new capture. */
    bool takeFresh() noexcept { const bool f = fresh_; fresh_ = false; return f; }
    const Spectrum& captured() const noexcept { return store_; }
    bool active() const noexcept { return hold_ || level_.value() > 0.0; }
    /** Listens to the input at all times; writes input * live + frozen sound back. */
    void process(double* l, double* r, int n) noexcept;

private:
    void capture() noexcept;
    void load() noexcept;
    void render() noexcept;
    void fft(bool inverse) noexcept;

    using Real = std::vector<double>;
    std::array<Real, 2> ring_, mag_, out_, phase_;
    Real window_, re_, im_, cosT_, sinT_, scratch_;
    std::vector<int> rev_;
    int ringPos_ = 0, outPos_ = 0, hopCount_ = 0, wait_ = 0;
    bool hold_ = false, captured_ = false, keep_ = false, fresh_ = false;
    double fs_ = 48000;
    Spectrum store_;
    double shift_ = 1, blur_ = 0, motion_ = 0.5;
    LinearRamp level_, live_;
    Random rng_ { 7 };
};

} // namespace polar
