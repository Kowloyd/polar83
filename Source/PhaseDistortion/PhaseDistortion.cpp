#include "PhaseDistortion/PhaseDistortion.h"

namespace polar {

void PhaseDistortion::prepare(double fs, int tick) {
    fs_ = fs; tick_ = tick;
    for (std::size_t i = 0; i < kStages; ++i) {      // fixed angle offsets decorrelate the stages
        const double a = 0.11 * (static_cast<double>(i) - 3.5) * ((i % 2) ? -1.0 : 1.0);
        cosOff_[i] = std::cos(a); sinOff_[i] = std::sin(a);
    }
    setOversampling(os_);
}

void PhaseDistortion::setOversampling(ph830::Oversampling os) noexcept {
    os_ = os;
    rate_ = fs_ * ph830::Oversampler::factor(os);
    envCoeff_ = 1.0 - std::exp(-1.0 / (0.010 * rate_));
    reset();
}

void PhaseDistortion::reset() noexcept {
    for (auto& c : ch_) { c.s.fill(0.0); c.env = c.fb = c.dcIn = c.dcOut = 0.0; c.os.setMode(os_); }
    phase_ = 0.0; snap_ = true;
}

void PhaseDistortion::update(const Values& v) noexcept {
    Controls t;
    const double amount = v[P::pdAmount];
    t.warp = amount * v[P::pdWarp] * 1.45;
    t.fold = 1.0 + 7.0 * amount * v[P::pdFold];
    t.asym = v[P::pdAsym];
    t.density = v[P::pdDensity];
    t.theta = std::asin(allPassFor(v[P::pdTension], rate_).k);
    t.fm = amount * v[P::pdDepth] * 1.45;
    t.fb = v[P::pdFeedback];
    inc_ = v[P::pdRate] / rate_;
    if (snap_) { c_ = t; d_ = Controls { 0, 0, 0, 0, 0, 0, 0 }; snap_ = false; return; }
    const double inv = 1.0 / (tick_ * ph830::Oversampler::factor(os_));
    d_ = { (t.warp - c_.warp) * inv, (t.fold - c_.fold) * inv, (t.asym - c_.asym) * inv, (t.density - c_.density) * inv,
           (t.theta - c_.theta) * inv, (t.fm - c_.fm) * inv, (t.fb - c_.fb) * inv };
}

double PhaseDistortion::step(std::size_t ch, double x) noexcept {
    auto& c = ch_[ch];
    c.env += envCoeff_ * (std::abs(x) - c.env);
    // Level-independent drive: quiet and loud passages are bent equally.
    double u = std::clamp(x / (1.6 * c.env + 0.004), -1.5, 1.5);
    u += c_.asym * 0.5 * (u * u - 0.5);
    const double shape = std::sin(0.5 * kPi * u * c_.fold);          // fold > 1 wraps the curve over
    const double osc = std::sin(2.0 * kPi * (phase_ + 0.25 * static_cast<double>(ch)));
    const double th = c_.theta + c_.warp * shape + c_.fm * osc;
    const double s0 = std::sin(th), c0 = std::cos(th);

    double y = softLimit(x + c_.fb * c.fb);
    for (std::size_t i = 0; i < kStages; ++i) {
        const double w = std::clamp(c_.density - static_cast<double>(i), 0.0, 1.0);
        if (w <= 0.0) { c.s[i] *= 0.999; continue; }
        const double k = s0 * cosOff_[i] + c0 * sinOff_[i];
        const double q = c0 * cosOff_[i] - s0 * sinOff_[i];
        const double out = k * y + q * c.s[i];
        c.s[i] = q * y - k * c.s[i];
        y += w * (out - y);
    }
    // Signal-dependent phase can rectify; remove DC (about 5 Hz) before output and feedback.
    c.dcOut = y - c.dcIn + (1.0 - 31.4 / rate_) * c.dcOut; c.dcIn = y;
    c.fb = c.dcOut;
    return c.dcOut * (1.0 - 0.35 * c_.fb);
}

void PhaseDistortion::process(double* l, double* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        const double start = phase_;
        l[i] = ch_[0].os.process(l[i], [this](double x) noexcept {
            c_.warp += d_.warp; c_.fold += d_.fold; c_.asym += d_.asym; c_.density += d_.density;
            c_.theta += d_.theta; c_.fm += d_.fm; c_.fb += d_.fb;
            phase_ = wrap01(phase_ + inc_);
            return step(0, x);
        });
        const double end = phase_;
        phase_ = start;
        r[i] = ch_[1].os.process(r[i], [this](double x) noexcept { phase_ = wrap01(phase_ + inc_); return step(1, x); });
        phase_ = end;
    }
}

} // namespace polar
