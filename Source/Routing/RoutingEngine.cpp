#include "Routing/RoutingEngine.h"

namespace polar {

Graph Graph::build(Mode mode, Topology topology, const std::array<Module, kNumSlots>& slots) noexcept {
    Graph g;
    auto stage = [&g]() -> Stage& { return g.stage[static_cast<std::size_t>(g.count++)]; };
    auto add = [](Stage& s, int side = 0) -> Branch& { auto& b = s.branch[static_cast<std::size_t>(s.count++)]; b.side = side; return b; };
    auto put = [](Branch& b, Module m) { if (m != Module::Empty) b.module[static_cast<std::size_t>(b.count++)] = m; };

    if (mode != Mode::Experimental) put(add(stage()), Module::Vintage);     // Vintage and Hybrid start with the PH-830
    if (mode == Mode::Vintage) return g;

    std::array<Module, kNumSlots> s = slots;                                // every module exists once
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (mode == Mode::Hybrid && s[i] == Module::Vintage) s[i] = Module::Empty;
        for (std::size_t j = 0; j < i; ++j) if (s[i] == s[j]) s[i] = Module::Empty;
    }
    switch (topology) {
        case Topology::Serial: { auto& b = add(stage()); for (auto m : s) put(b, m); break; }
        case Topology::Parallel: {
            auto& st = stage();
            for (auto m : s) if (m != Module::Empty) put(add(st), m);
            if (st.count == 0) add(st);
            break;
        }
        case Topology::Split: case Topology::Dual: {
            auto& st = stage();
            const bool dual = topology == Topology::Dual;
            auto& a = add(st, dual ? -1 : 0); put(a, s[0]); put(a, s[1]);
            auto& b = add(st, dual ? 1 : 0);  put(b, s[2]); put(b, s[3]);
            put(add(stage()), s[4]);
            break;
        }
        case Topology::Fan: {
            put(add(stage()), s[0]);
            auto& st = stage();
            for (std::size_t i = 1; i < 4; ++i) if (s[i] != Module::Empty) put(add(st), s[i]);
            if (st.count == 0) add(st);
            put(add(stage()), s[4]);
        }
    }
    return g;
}

bool Graph::operator==(const Graph& o) const noexcept {
    if (count != o.count) return false;
    for (std::size_t s = 0; s < static_cast<std::size_t>(count); ++s) {
        if (stage[s].count != o.stage[s].count) return false;
        for (std::size_t b = 0; b < static_cast<std::size_t>(stage[s].count); ++b) {
            const auto& x = stage[s].branch[b]; const auto& y = o.stage[s].branch[b];
            if (x.count != y.count || x.side != y.side || x.module != y.module) return false;
        }
    }
    return true;
}

void RoutingEngine::prepare(double fs, int tick) {
    fs_ = fs; tick_ = tick;
    vintage.prepare(fs);
    matrix.prepare(fs, tick); freeze.prepare(fs, tick); distortion.prepare(fs, tick);
    resonator.prepare(fs, tick); spatial.prepare(fs, tick);
    duck_.prepare(fs, 0.012);
    for (auto& m : mixes_) m.prepare(fs, 0.020);
    for (auto& d : loop_) d.prepare(static_cast<int>(fs * 1.02));
    powerCoeff_ = 1.0 - std::exp(-1.0 / (0.15 * fs));
    reset();
}

void RoutingEngine::reset() noexcept {
    vintage.reset(); matrix.reset(); freeze.reset(); distortion.reset(); resonator.reset(); spatial.reset();
    for (auto& d : dry_) for (auto& c : d) c.reset();
    for (auto& d : pad_) for (auto& c : d) c.reset();
    for (auto& c : tail_) c.reset();
    for (auto& d : loop_) d.reset();
    for (auto& f : loopFilter_) f.reset();
    idle_.fill(false);
    inPower_ = outPower_ = 0; first_ = true;
    duck_.snap(1.0);
}

void RoutingEngine::setOversampling(ph830::Oversampling os) noexcept {
    os_ = os;
    distortion.setOversampling(os);
    for (int m = 0; m < kNumModules; ++m)
        for (auto& c : dry_[static_cast<std::size_t>(m)]) { c.reset(); c.setDelay(moduleLatency(static_cast<Module>(m))); }
    install();
}

int RoutingEngine::moduleLatency(Module m) const noexcept {
    return m == Module::Vintage || m == Module::Distortion ? ph830::Oversampler::latency(os_) : 0;
}

/** Computes the delays that keep parallel branches aligned and the total latency constant. */
void RoutingEngine::install() noexcept {
    int total = 0;
    for (int s = 0; s < graph_.count; ++s) {
        const auto& st = graph_.stage[static_cast<std::size_t>(s)];
        std::array<int, kNumSlots> lat {}; int longest = 0;
        for (int b = 0; b < st.count; ++b) {
            const auto& br = st.branch[static_cast<std::size_t>(b)];
            for (int i = 0; i < br.count; ++i) lat[static_cast<std::size_t>(b)] += moduleLatency(br.module[static_cast<std::size_t>(i)]);
            longest = std::max(longest, lat[static_cast<std::size_t>(b)]);
        }
        for (int b = 0; b < st.count; ++b)
            for (auto& c : pad_[static_cast<std::size_t>(s * kNumSlots + b)]) { c.reset(); c.setDelay(longest - lat[static_cast<std::size_t>(b)]); }
        total += longest;
    }
    for (auto& c : tail_) { c.reset(); c.setDelay(latency() - total); }
}

ph830::EngineParams RoutingEngine::vintageParams(const Values& v) const noexcept {
    ph830::EngineParams p;
    auto channel = [&v](int first) {
        const int d = first - P::vPhaseL;
        ph830::ChannelParams c;
        c.phaseShift = v.on(P::vPhaseL + d); c.shiftKnob = v[P::vShiftL + d];
        c.intensity = v[P::vIntL + d];       c.resonance = v[P::vResL + d];
        c.input  = static_cast<ph830::InputLevel>(v.choice(P::vInL + d));
        c.output = static_cast<ph830::OutputLevel>(v.choice(P::vOutL + d));
        return c;
    };
    p.channel = { channel(P::vPhaseL), channel(P::vPhaseR) };
    p.rateHz = v[P::vRate];
    p.waveform = static_cast<ph830::Waveform>(v.choice(P::vWave));
    p.invertRight = v.on(P::vInvert);
    p.oversampling = os_;
    return p;                                          // authentic stays on: the engine is untouched
}

bool RoutingEngine::update(const Values& v, int matrixConfig) noexcept {
    const auto mode = static_cast<Mode>(v.choice(P::mode));
    std::array<Module, kNumSlots> slots {};
    for (int i = 0; i < kNumSlots; ++i) slots[static_cast<std::size_t>(i)] = static_cast<Module>(v.choice(P::slot1 + i));
    next_ = Graph::build(mode, static_cast<Topology>(v.choice(P::topology)), slots);
    if (first_) { graph_ = next_; install(); duck_.snap(1.0); }
    else if (!(next_ == graph_)) {
        duck_.set(0.0);                                // fade out, rewire in silence, fade in
        if (duck_.value() <= 0.0) { graph_ = next_; install(); duck_.set(1.0); }
    } else duck_.set(1.0);

    const bool open = mode != Mode::Vintage;
    const std::array<double, kNumModules> mix {
        0.0, mode != Mode::Experimental || v.on(P::vOn) ? 1.0 : 0.0,
        open && v.on(P::mxOn) ? v[P::mxMix] : 0.0, open && v.on(P::pdOn) ? v[P::pdMix] : 0.0,
        open && v.on(P::rsOn) ? v[P::rsMix] : 0.0, open && v.on(P::spOn) ? v[P::spMix] : 0.0 };
    for (std::size_t m = 0; m < mix.size(); ++m) { if (first_) mixes_[m].snap(mix[m]); else mixes_[m].set(mix[m]); }

    vintage.setParams(vintageParams(v));
    auto live = MatrixSettings::from(v);
    if (matrixConfig >= 0) live.config = matrixConfig;
    bool captured = false;
    auto needed = [&](Module m) { const auto k = static_cast<std::size_t>(m); return mix[k] > 0.0 || mixes_[k].value() > 0.0; };
    captured = freeze.update(v, live, open);
    if (needed(Module::Matrix))     matrix.update(live);
    if (needed(Module::Distortion)) distortion.update(v);
    if (needed(Module::Resonator))  resonator.update(v);
    if (needed(Module::Spatial))    spatial.update(v);

    // Global loop. The governor lowers the gain when the modules amplify, so the loop gain stays < 1.
    const double boost = std::sqrt((outPower_ + 1.0e-9) / (inPower_ + 1.0e-9));
    const double amount = open ? v[P::gfAmount] / std::max(1.0, boost) : 0.0;
    const double time = std::max(static_cast<double>(kMaxTick) + 2.0, v[P::gfTime] * 0.001 * fs_);
    if (first_) { gfAmount_ = amount; gfTime_ = time; }
    gfStep_ = (amount - gfAmount_) / tick_;
    gfTimeStep_ = std::clamp((time - gfTime_) / tick_ * 0.02, -0.5, 0.5);       // tape-like glide
    gfCross_ = v[P::gfCross];
    gHigh_ = LoopFilter::coeff(v[P::gfTone], fs_); gLow_ = LoopFilter::coeff(35.0, fs_);
    first_ = false;
    return captured;
}

void RoutingEngine::run(Module m, double* l, double* r, int n) noexcept {
    const auto k = static_cast<std::size_t>(m);
    auto& mix = mixes_[k];
    if (m == Module::Empty) return;
    Buffer dl, dr;
    for (int i = 0; i < n; ++i) {
        const auto q = static_cast<std::size_t>(i);
        dl[q] = dry_[k][0].process(l[i]); dr[q] = dry_[k][1].process(r[i]);
    }
    const double before = mix.value();
    double after = before;
    std::array<double, kMaxTick> g;
    for (int i = 0; i < n; ++i) { after = mix.next(); g[static_cast<std::size_t>(i)] = after; }
    if (before <= 0.0 && after <= 0.0) {                                       // off: costs nothing
        if (!idle_[k]) {
            idle_[k] = true;
            switch (m) {
                case Module::Vintage: vintage.reset(); break;
                case Module::Matrix: matrix.reset(); break;
                case Module::Distortion: distortion.reset(); break;
                case Module::Resonator: resonator.reset(); break;
                case Module::Spatial: spatial.reset(); break;
                default: break;
            }
        }
        std::copy(dl.begin(), dl.begin() + n, l); std::copy(dr.begin(), dr.begin() + n, r);
        return;
    }
    idle_[k] = false;
    switch (m) {
        case Module::Vintage: vintage.process(l, r, l, r, n); break;
        case Module::Matrix: {
            if (freeze.active()) {
                Buffer il, ir;
                std::copy(l, l + n, il.begin()); std::copy(r, r + n, ir.begin());
                matrix.process(l, r, n);
                freeze.process(il.data(), ir.data(), l, r, n);
            } else matrix.process(l, r, n);
            break;
        }
        case Module::Distortion: distortion.process(l, r, n); break;
        case Module::Resonator: resonator.process(l, r, n); break;
        case Module::Spatial: spatial.process(l, r, n); break;
        default: break;
    }
    for (int i = 0; i < n; ++i) {
        const auto q = static_cast<std::size_t>(i);
        l[i] = dl[q] + g[q] * (l[i] - dl[q]); r[i] = dr[q] + g[q] * (r[i] - dr[q]);
    }
}

void RoutingEngine::process(double* l, double* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        gfAmount_ += gfStep_; gfTime_ += gfTimeStep_;
        const double a = loopFilter_[0].process(loop_[0].read(gfTime_), gLow_, gHigh_);
        const double b = loopFilter_[1].process(loop_[1].read(gfTime_ * 0.97), gLow_, gHigh_);
        l[i] += gfAmount_ * lerp(a, b, gfCross_);
        r[i] += gfAmount_ * lerp(b, a, gfCross_);
        inPower_ += powerCoeff_ * (l[i] * l[i] + r[i] * r[i] - inPower_);
    }
    for (int s = 0; s < graph_.count; ++s) {
        const auto& st = graph_.stage[static_cast<std::size_t>(s)];
        auto branch = [&](int b, double* x, double* y) {
            const auto& br = st.branch[static_cast<std::size_t>(b)];
            for (int i = 0; i < br.count; ++i) run(br.module[static_cast<std::size_t>(i)], x, y, n);
            auto& p = pad_[static_cast<std::size_t>(s * kNumSlots + b)];
            for (int i = 0; i < n; ++i) { x[i] = p[0].process(x[i]); y[i] = p[1].process(y[i]); }
        };
        if (st.count == 1) { branch(0, l, r); continue; }
        Buffer sl {}, sr {}, bl, br;
        const bool dual = st.branch[0].side != 0;
        const double gain = dual ? 1.0 : 1.0 / st.count;
        for (int b = 0; b < st.count; ++b) {
            std::copy(l, l + n, bl.begin()); std::copy(r, r + n, br.begin());
            branch(b, bl.data(), br.data());
            const int side = st.branch[static_cast<std::size_t>(b)].side;
            for (int i = 0; i < n; ++i) {
                const auto q = static_cast<std::size_t>(i);
                if (side <= 0) sl[q] += gain * bl[q];
                if (side >= 0) sr[q] += gain * br[q];
            }
        }
        std::copy(sl.begin(), sl.begin() + n, l); std::copy(sr.begin(), sr.begin() + n, r);
    }
    for (int i = 0; i < n; ++i) {
        const double d = duck_.next();
        l[i] = tail_[0].process(l[i]) * d; r[i] = tail_[1].process(r[i]) * d;
        outPower_ += powerCoeff_ * (l[i] * l[i] + r[i] * r[i] - outPower_);
        loop_[0].write(softLimit(l[i], 0.7, 0.5)); loop_[1].write(softLimit(r[i], 0.7, 0.5));
    }
}

} // namespace polar
