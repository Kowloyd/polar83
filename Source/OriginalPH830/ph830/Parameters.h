#pragma once
#include <array>

namespace ph830 {

enum class InputLevel  { Minus20 = 0, Zero = 1, Plus20 = 2 };  // nominal level of the source
enum class OutputLevel { Zero = 0, Minus20 = 1 };
enum class Waveform    { Sine = 0, Triangle = 1, Sawtooth = 2 };
enum class ExtraWave   { Off = 0, PureSine = 1, FallingSaw = 2, Square = 3 };
enum class RemoteTarget { Left = 0, Both = 1, Right = 2 };
enum class TriggerMode { Original = 0, CycleStart = 1 };
enum class Oversampling { x1 = 0, x2 = 1, x4 = 2 };

struct ChannelParams {
    bool        phaseShift = true;
    double      intensity  = 0.5;   // 0..1
    double      shiftKnob  = 0.5;   // 0..1, panel travel; 0.5 = 1 kHz
    double      resonance  = 0.0;   // 0..1
    InputLevel  input      = InputLevel::Zero;
    OutputLevel output     = OutputLevel::Zero;
};

/** One EXT CV jack. Inserting a plug replaces the normalled source, as on the hardware. */
struct CvInput {
    bool   connected = false;
    double volts     = 0.0;
};

/** Modern functions. All are ignored while EngineParams::authentic is true. */
struct Extensions {
    bool tempoSync = false;                       // rate and phase are supplied by the host
    bool rateRange = false;  double rateMultiply  = 1.0;
    bool depthRange = false; double depthMultiply = 1.0;
    bool stereoPhase = false; double rightPhase   = 0.0;  // cycles, 0..1
    ExtraWave wave = ExtraWave::Off;
    TriggerMode triggerMode = TriggerMode::Original;
    bool width = false;      double widthAmount   = 1.0;  // 0..2
    bool mix = false;        double mixAmount     = 1.0;  // 0..1
    bool trim = false;       double trimDb        = 0.0;
    bool tolerance = false;  double toleranceAmount = 0.5;
    bool noise = false;      double noiseDb       = -80.0;
};

struct EngineParams {
    std::array<ChannelParams, 2> channel {};
    Waveform     waveform    = Waveform::Sine;
    double       rateHz      = 0.3;
    bool         invertRight = false;
    RemoteTarget remoteTarget = RemoteTarget::Both;
    bool         remotePhaseOn  = true;   // no pedal plugged in = phase shift active
    bool         remoteInvertOn = true;   // no pedal plugged in = INVERTER switch decides
    CvInput      cvLeft, cvBoth, cvRight;
    bool         bypass      = false;
    bool         authentic   = true;
    Oversampling oversampling = Oversampling::x2; // numerical quality, not a sound "extension"
    double       hostRateHz  = 0.0;               // used when tempoSync is active
    Extensions   ext {};
};

/** Returns a copy with every non-original function neutralised when AUTHENTIC is on. */
inline EngineParams effectiveParams(EngineParams p) {
    if (p.authentic) p.ext = Extensions {};
    return p;
}

} // namespace ph830
