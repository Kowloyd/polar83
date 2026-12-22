#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Spectral Audio Freeze: captures the magnitude spectrum of the last input and sustains it.
    Independent from Phase Freeze. The captured sound itself is not stored in presets. */
class SpectralFreeze {
public:
    static constexpr int kOrder = 12, kSize = 1 << kOrder, kHop = kSize / 4, kBins = kSize / 2 + 1;
    void prepare(double fs);
    void reset() noexcept;
    void update(const Values& v) noexcept;
    bool active() const noexcept { return hold_ || level_.value() > 0.0; }
    /** Listens to the input at all times; writes input * live + frozen sound back. */
    void process(double* l, double* r, int n) noexcept;

private:
    void capture() noexcept;
    void render() noexcept;
    void fft(bool inverse) noexcept;

    using Real = std::vector<double>;
    std::array<Real, 2> ring_, mag_, out_, phase_;
    Real window_, re_, im_, cosT_, sinT_, scratch_;
    std::vector<int> rev_;
    int ringPos_ = 0, outPos_ = 0, hopCount_ = 0, wait_ = 0;
    bool hold_ = false, captured_ = false;
    double shift_ = 1, blur_ = 0, motion_ = 0.5;
    LinearRamp level_, live_;
    Random rng_ { 7 };
};

} // namespace polar
