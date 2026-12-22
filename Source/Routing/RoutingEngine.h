#pragma once
#include "PhaseDistortion/PhaseDistortion.h"
#include "PhaseFreeze/PhaseFreeze.h"
#include "PhaseMatrix/PhaseMatrix.h"
#include "Resonator/Resonator.h"
#include "SpatialPhase/SpatialPhase.h"
#include "ph830/PH830Engine.h"

namespace polar {

enum class Module : int { Empty, Vintage, Matrix, Distortion, Resonator, Spatial, count };
enum class Topology : int { Serial, Parallel, Split, Dual, Fan };
enum class Mode : int { Vintage, Hybrid, Experimental };
inline constexpr int kNumModules = static_cast<int>(Module::count);
inline constexpr int kNumSlots = 5;

/** The signal graph: up to four stages in series, each with up to five parallel branches.
    A new module needs a Module entry and a case in run() / updateModule(), nothing else. */
struct Graph {
    struct Branch { std::array<Module, kNumSlots> module {}; int count = 0; int side = 0; };  // side: 0 both, -1 L, +1 R
    struct Stage { std::array<Branch, kNumSlots> branch {}; int count = 0; };
    std::array<Stage, 4> stage {};
    int count = 0;
    static Graph build(Mode mode, Topology t, const std::array<Module, kNumSlots>& slots) noexcept;
    bool operator==(const Graph& o) const noexcept;
};

class RoutingEngine {
public:
    void prepare(double fs, int tick);
    void reset() noexcept;
    void setOversampling(ph830::Oversampling os) noexcept;
    int latency() const noexcept { return 2 * ph830::Oversampler::latency(os_); }

    /** Once per tick. matrixConfig: -1 = panel setting. Returns true after a new phase capture. */
    bool update(const Values& v, int matrixConfig) noexcept;
    void process(double* l, double* r, int n) noexcept;

    ph830::PH830Engine vintage;
    PhaseMatrix matrix;
    PhaseFreeze freeze;
    PhaseDistortion distortion;
    Resonator resonator;
    SpatialPhase spatial;
    bool moduleActive(Module m) const noexcept { return mixes_[static_cast<std::size_t>(m)].value() > 0.0; }

private:
    using Buffer = std::array<double, kMaxTick>;
    void run(Module m, double* l, double* r, int n) noexcept;
    int moduleLatency(Module m) const noexcept;
    void install() noexcept;
    ph830::EngineParams vintageParams(const Values& v) const noexcept;

    double fs_ = 48000; int tick_ = 32;
    ph830::Oversampling os_ = ph830::Oversampling::x2;
    Graph graph_, next_;
    bool first_ = true;
    LinearRamp duck_;
    std::array<LinearRamp, kNumModules> mixes_ {};
    std::array<bool, kNumModules> idle_ {};
    std::array<std::array<AlignDelay, 2>, kNumModules> dry_ {};
    std::array<std::array<AlignDelay, 2>, 4 * kNumSlots> pad_ {};
    std::array<AlignDelay, 2> tail_ {};

    // Global feedback loop
    std::array<DelayLine, 2> loop_;
    std::array<LoopFilter, 2> loopFilter_ {};
    double gfAmount_ = 0, gfStep_ = 0, gfTime_ = 9000, gfTimeStep_ = 0, gfCross_ = 0, gHigh_ = 1, gLow_ = 0;
    double inPower_ = 0, outPower_ = 0, powerCoeff_ = 0.0001;
};

} // namespace polar
