#include "PhaseMatrix/PhaseMatrix.h"
#include <complex>

namespace polar {

MatrixSettings MatrixSettings::from(const Values& v) noexcept {
    MatrixSettings s;
    s.config = v.choice(P::mxConfig);     s.stages = v.choice(P::mxStages);
    s.freq = v[P::mxFreq];                s.spread = v[P::mxSpread];
    s.lineOffset = v[P::mxOffset];        s.stereoOffset = v[P::mxStereo];
    s.feedback = v[P::mxFeedback];        s.cross = v[P::mxCross];
    s.twist = v[P::mxTwist];              s.timeMs = v[P::mxTime];
    s.lowCut = v[P::mxLowCut];            s.highCut = v[P::mxHighCut];
    s.invert = v.on(P::mxInvert);
    return s;
}

void PhaseMatrix::prepare(double fs, int tick) {
    fs_ = fs; tick_ = tick;
    blend_ = 1.0 - std::exp(-tick / (fs * 0.015));                   // routing changes glide, 15 ms
    for (auto& d : delay_) d.prepare(static_cast<int>(fs * 0.062));
    reset();
}

void PhaseMatrix::reset() noexcept {
    for (auto& s : state_) s.fill(0.0);
    for (auto& d : delay_) d.reset();
    for (auto& f : filter_) f.reset();
    snap_ = true;
}

PhaseMatrix::Network PhaseMatrix::target(const MatrixSettings& s) noexcept {
    enum { A, B, C, D };
    Network n;
    Mat F {};
    const double h = 0.5, d = 0.70710678;
    switch (s.config) {
        case 0: case 2:                                              // Serial, Stereo Cross
            n.in = { 1, 0, 1, 0 }; n.S[B][A] = n.S[D][C] = 1; n.out = { 0, 1, 0, 1 };
            if (s.config == 0) { F[A][B] = 1; F[C][D] = 1; }
            else               { F[A][D] = 1; F[C][B] = 1; }
            break;
        case 1:                                                      // Parallel
            n.in = { 1, 1, 1, 1 }; n.out = { d, d, d, d };
            for (int i = 0; i < 4; ++i) F[static_cast<std::size_t>(i)][static_cast<std::size_t>(i)] = 1;
            break;
        case 3:                                                      // Dual Independent
            n.in = { 1, 0, 0, 1 }; n.out = { 1, 0, 0, 1 }; F[A][A] = 1; F[D][D] = -1;
            break;
        case 4:                                                      // Recursive: a loop within a loop
            n.in = { 1, 0, 1, 0 }; n.S[B][A] = n.S[D][C] = 1; n.out = { h, d, h, d };
            F[A][A] = -h; F[A][B] = h; F[C][C] = -h; F[C][D] = h;
            break;
        default: {                                                   // Experimental: rotating 4x4 matrix
            n.in = { 1, d, 1, d }; n.out = { d, -d, d, -d };
            for (std::size_t i = 0; i < 4; ++i) for (std::size_t j = 0; j < 4; ++j) F[i][j] = (i == j ? 1.0 : 0.0) - 0.5;
            const int pairs[4][2] = { { A, B }, { C, D }, { A, C }, { B, D } };
            for (int p = 0; p < 4; ++p) {
                const double a = s.twist * kPi * (0.5 + 0.21 * p), co = std::cos(a), si = std::sin(a);
                auto& u = F[static_cast<std::size_t>(pairs[p][0])]; auto& w = F[static_cast<std::size_t>(pairs[p][1])];
                for (std::size_t j = 0; j < 4; ++j) { const double x = u[j], y = w[j]; u[j] = co * x - si * y; w[j] = si * x + co * y; }
            }
        }
    }
    // Cross: rotate left rows against right rows. A rotation leaves the loop gain unchanged.
    const double a = s.cross * kPi * 0.5, co = std::cos(a), si = std::sin(a);
    for (std::size_t j = 0; j < 4; ++j)
        for (std::size_t k = 0; k < 2; ++k) {
            const double x = F[k][j], y = F[k + 2][j];
            F[k][j] = co * x - si * y; F[k + 2][j] = si * x + co * y;
        }
    const double g = std::clamp(s.feedback, -0.98, 0.98);
    for (auto& row : F) for (auto& x : row) x *= g;
    n.F = F;
    const double level = std::sqrt(1.0 - g * g);                     // keeps noise power roughly constant
    for (auto& x : n.in) x *= level;
    if (s.invert) for (auto& x : n.out) x = -x;
    return n;
}

void PhaseMatrix::update(const MatrixSettings& s) noexcept {
    const auto t = target(s);
    const double b = snap_ ? 1.0 : blend_;
    for (std::size_t i = 0; i < 4; ++i) {
        for (std::size_t j = 0; j < 4; ++j) {
            net_.F[i][j] += b * (t.F[i][j] - net_.F[i][j]);
            net_.S[i][j] += b * (t.S[i][j] - net_.S[i][j]);
        }
        net_.in[i] += b * (t.in[i] - net_.in[i]);
        net_.out[i] += b * (t.out[i] - net_.out[i]);
    }

    const double st = std::exp2(0.5 * s.stereoOffset);
    const double lineHz[4] = { s.freq / st, s.freq / st * std::exp2(s.lineOffset),
                               s.freq * st, s.freq * st * std::exp2(s.lineOffset) };
    const int count = std::clamp(s.stages, 1, kStages);
    const double ratio = count > 1 ? std::exp2(s.spread / (count - 1)) : 1.0;
    const double start = std::exp2(-0.5 * s.spread);
    for (std::size_t i = 0; i < 4; ++i) {
        double hz = lineHz[i] * start;
        for (std::size_t k = 0; k < kStages; ++k, hz *= ratio) {
            // An unused stage becomes a wire (k = 1), so changing the count glides too.
            const AllPassCoeff c = static_cast<int>(k) < count ? allPassFor(hz, fs_) : AllPassCoeff {};
            if (snap_) { co_[i][k] = c; step_[i][k] = { 0.0, 0.0 }; }
            else {
                // A chord between two points of the unit circle stays inside it: never expands energy.
                AllPassCoeff goal { co_[i][k].k + 0.5 * (c.k - co_[i][k].k), co_[i][k].c + 0.5 * (c.c - co_[i][k].c) };
                const double norm = 1.0 / std::max(1.0e-9, std::sqrt(goal.k * goal.k + goal.c * goal.c));
                goal.k *= norm; goal.c *= norm;
                step_[i][k] = { (goal.k - co_[i][k].k) / tick_, (goal.c - co_[i][k].c) / tick_ };
            }
        }
    }
    const double time = std::max(1.0, s.timeMs * 0.001 * fs_);
    timeStep_ = snap_ ? 0.0 : 0.15 * (time - time_) / tick_;
    if (snap_) time_ = time;
    gLow_ = LoopFilter::coeff(s.lowCut, fs_);
    gHigh_ = LoopFilter::coeff(s.highCut, fs_);
    panGain_ = { std::min(1.0, 1.0 - s.pan), std::min(1.0, 1.0 + s.pan) };
    snap_ = false;
}

void PhaseMatrix::process(double* l, double* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        time_ += timeStep_;
        std::array<double, kLines> fb, y {};
        for (std::size_t j = 0; j < kLines; ++j) fb[j] = filter_[j].process(delay_[j].read(time_), gLow_, gHigh_);

        for (std::size_t j = 0; j < kLines; ++j) {
            double x = net_.in[j] * (j < 2 ? l[i] : r[i]);
            for (std::size_t m = 0; m < kLines; ++m) x += net_.F[j][m] * fb[m];
            for (std::size_t m = 0; m < j; ++m)      x += net_.S[j][m] * y[m];
            x = softLimit(x);
            auto& st = state_[j]; auto& co = co_[j]; const auto& dc = step_[j];
            for (std::size_t s = 0; s < kStages; ++s) {
                co[s].k += dc[s].k; co[s].c += dc[s].c;
                const double out = co[s].k * x + co[s].c * st[s];
                st[s] = co[s].c * x - co[s].k * st[s];
                x = out;
            }
            y[j] = x;
            delay_[j].write(x);
        }
        l[i] = panGain_[0] * (net_.out[0] * y[0] + net_.out[1] * y[1]);
        r[i] = panGain_[1] * (net_.out[2] * y[2] + net_.out[3] * y[3]);
    }
}

double PhaseMatrix::response(const MatrixSettings& s, double fs, double hz) noexcept {
    using C = std::complex<double>;
    const Network n = target(s);
    const C z = std::polar(1.0, -2.0 * kPi * hz / fs);
    const double gl = std::tan(kPi * std::min(s.lowCut, 0.45 * fs) / fs), gh = std::tan(kPi * std::min(s.highCut, 0.45 * fs) / fs);
    const C w = (1.0 - z) / (1.0 + z);                               // bilinear s
    const double d = std::max(1.0, s.timeMs * 0.001 * fs), f = d - std::floor(d);
    const C delay = std::polar(1.0, -2.0 * kPi * hz * std::floor(d) / fs) * (1.0 - f + f * z);
    const C loop = gh / (w + gh) * w / (w + gl) * delay;

    std::array<C, 4> ap;
    const double st = std::exp2(0.5 * s.stereoOffset);
    const int count = std::clamp(s.stages, 1, kStages);
    for (std::size_t i = 0; i < 4; ++i) {
        double line = (i < 2 ? s.freq / st : s.freq * st) * (i % 2 ? std::exp2(s.lineOffset) : 1.0) * std::exp2(-0.5 * s.spread);
        ap[i] = 1.0;
        for (int k = 0; k < count; ++k) {
            const double c = allPassFor(line, fs).k;
            ap[i] *= (c + z) / (1.0 + c * z);
            if (count > 1) line *= std::exp2(s.spread / (count - 1));
        }
    }
    // Solve y = AP (I + F loop y + S y) by elimination.
    std::array<std::array<C, 5>, 4> m;
    for (std::size_t i = 0; i < 4; ++i) {
        for (std::size_t j = 0; j < 4; ++j) m[i][j] = (i == j ? 1.0 : 0.0) - ap[i] * (n.F[i][j] * loop + n.S[i][j]);
        m[i][4] = ap[i] * n.in[i];
    }
    for (std::size_t c = 0; c < 4; ++c) {
        std::size_t p = c;
        for (std::size_t i = c + 1; i < 4; ++i) if (std::abs(m[i][c]) > std::abs(m[p][c])) p = i;
        std::swap(m[c], m[p]);
        for (std::size_t i = 0; i < 4; ++i) if (i != c) { const C q = m[i][c] / m[c][c]; for (std::size_t j = c; j < 5; ++j) m[i][j] -= q * m[c][j]; }
    }
    const C wet = n.out[0] * m[0][4] / m[0][0] + n.out[1] * m[1][4] / m[1][1];
    return std::abs(wet);
}

} // namespace polar
