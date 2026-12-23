#pragma once
#include "MotionRecorder/MotionRecorder.h"
#include "PhaseEvolution/PhaseEvolution.h"
#include "PhaseFreeze/SpectralFreeze.h"
#include "Routing/RoutingEngine.h"
#include "TimeDesigner/TimeDesigner.h"

namespace polar {

/** Audio thread -> GUI. Plain atomics; a missed update is harmless. */
struct Telemetry {
    std::array<std::atomic<float>, kNumParams> effective {};        // normalised, after modulation
    std::array<std::atomic<float>, 2> in {}, wet {}, out {};        // peaks, taken by the reader
    std::array<std::atomic<float>, kNumSources> source {};
    std::array<std::atomic<float>, 2> shiftHz {};
    std::atomic<float> correlation { 1 }, reduction { 1 }, timePos { 0 }, vintagePhase { 0 }, matrixConfig { 0 };
    std::atomic<bool> timeRunning { false };
    std::atomic<int> step { 0 };
    static void raise(std::atomic<float>& a, double v) noexcept { if (v > a.load(std::memory_order_relaxed)) a.store(static_cast<float>(v), std::memory_order_relaxed); }
    static float take(std::atomic<float>& a) noexcept { return a.exchange(0.0f, std::memory_order_relaxed); }
};

struct FreezeSnapshot { MatrixSettings settings; bool valid = false; };

/** Complete POLAR 83 processor. Standard C++ only; the plugin is a thin shell around it.
    prepare() allocates. Everything else is real-time safe: no allocation, no locks. */
class PolarEngine {
public:
    PolarEngine() { setDefaults(); }

    void prepare(double sampleRate);
    void reset() noexcept;

    /** Panel values, normalised 0..1. Audio thread. */
    void setParam(int i, float norm) noexcept { base_[static_cast<std::size_t>(i)] = std::isfinite(norm) ? std::clamp(norm, 0.0f, 1.0f) : 0.0f; }
    void setPlain(int i, double plain) noexcept { setParam(i, static_cast<float>(toNorm(paramInfo(i), plain))); }
    void setDefaults() noexcept { for (int i = 0; i < kNumParams; ++i) setPlain(i, paramInfo(i).def); }
    void setHost(const HostInfo& h) noexcept { host_ = h; }
    void setModWheel(double x) noexcept { mod_.setModWheel(x); }

    enum class Trigger { Button, Midi };
    void trigger(Trigger source) noexcept;
    void stopTimeline() noexcept { time_.stop(); }

    /** Any block length, in-place allowed. The result does not depend on the block length. */
    void process(const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;

    int latency() const noexcept { return routing_.latency(); }
    static int latencyFor(int oversampling) noexcept { return 2 * ph830::Oversampler::latency(static_cast<ph830::Oversampling>(oversampling)); }

    // Message thread -> audio thread (lock-free, one writer)
    Mailbox<Timeline> timeline;
    Mailbox<MotionData> motion;
    Mailbox<FreezeSnapshot> freezeIn;
    Mailbox<Spectrum> spectrumIn;
    // Audio thread -> message thread (one reader)
    Mailbox<FreezeSnapshot> freezeOut;
    Mailbox<Spectrum> spectrumOut;
    Telemetry telemetry;

private:
    void controlTick() noexcept;
    void refresh(int i, double norm) noexcept;

    double fs_ = 48000; int tick_ = 32, pos_ = 0;
    double smooth_ = 0.1, peak_ = 0;
    bool first_ = true, transient_ = false;
    std::array<float, kNumParams> base_ {};
    std::array<double, kNumParams> eff_ {}, cached_ {};
    std::array<ParamInfo, kNumParams> info_ {};
    Values v_;
    HostInfo host_;

    ModulationEngine mod_;
    MotionPlayer player_;
    TimeDesigner time_;
    PhaseEvolution evolution_;
    SpectralFreeze spectral_;
    RoutingEngine routing_;

    std::array<AlignDelay, 2> dry_ {};
    LinearRamp inGain_, outGain_, mix_, width_, bypass_, mono_, fade_;
    std::array<double, 2> dcIn_ {}, dcOut_ {};
    double limiter_ = 1, release_ = 0.0002, corrLR_ = 0, corrL_ = 0, corrR_ = 0, corrCoeff_ = 0.0002;
};

} // namespace polar
