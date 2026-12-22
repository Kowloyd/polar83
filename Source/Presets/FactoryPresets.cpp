#include "Presets/FactoryPresets.h"

namespace polar {
namespace {
using V = std::vector<std::pair<int, double>>;
using S = ModSource;
constexpr double kHy = 1, kEx = 2;                                  // operating modes
enum { SER, PAR, CROSS, DUAL, RECUR, MATRIX };                      // matrix routings
enum { HARM, INHARM, METAL, BELL, INDUS, EXPER };                   // resonator types
enum { SINE, TRI, SAW, SQUARE, RANDOM, SH, SMOOTH };                // LFO types

V join(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
V route(int n, S src, int dst, double amount) {
    const int b = P::m1Src + 3 * (n - 1);
    return { { b, static_cast<double>(src) }, { b + 1, static_cast<double>(kDests.fromParam[static_cast<std::size_t>(dst)]) }, { b + 2, amount } };
}
V operator+(const V& a, const V& b) { return join(a, b); }
V both(int leftParam, double x) { return { { leftParam, x }, { leftParam + (P::vPhaseR - P::vPhaseL), x } }; }

V matrix(int config, double hz, double fb, double mix) { return { { P::mxOn, 1 }, { P::mxConfig, config }, { P::mxFreq, hz }, { P::mxFeedback, fb }, { P::mxMix, mix } }; }
V reson(int type, double hz, double decay, double mix) { return { { P::rsOn, 1 }, { P::rsType, type }, { P::rsFreq, hz }, { P::rsDecay, decay }, { P::rsMix, mix } }; }
V space(double width, double orbit, double rate, double decorr) { return { { P::spOn, 1 }, { P::spWidth, width }, { P::spOrbit, orbit }, { P::spRate, rate }, { P::spDecorr, decorr } }; }
V lfo(int n, int type, double hz) { const int b = P::l1Type + (n - 1) * kLfoStride; return { { b, type }, { b + 1, hz } }; }
V evolve(double seconds, double complexity, double stability, double mutation, double harmonic) {
    return { { P::evOn, 1 }, { P::evLength, seconds }, { P::evComplex, complexity }, { P::evStable, stability }, { P::evMutate, mutation }, { P::evHarmonic, harmonic } }; }
V timeline(double seconds, double mode, double trig) { return { { P::tdOn, 1 }, { P::tdLength, seconds }, { P::tdMode, mode }, { P::tdTrig, trig } }; }
constexpr auto SR = Curve::SmoothRandom; constexpr auto EXP = Curve::Exponential; constexpr auto LOGC = Curve::Logarithmic; constexpr auto BEZ = Curve::Bezier;

std::vector<FactoryPreset> build() {
    std::vector<FactoryPreset> p;
    auto add = [&p](const char* n, const char* c, const char* d, V v, std::vector<PresetLane> l = {}) { p.push_back({ n, c, d, std::move(v), std::move(l) }); };

    const char* c = "Vintage PH-830";
    add("Panel Default", c, "All controls at their centre, inverter on: wide, slow stereo sweep.", {});
    add("Slow Mono Swirl", c, "Both channels move together. For electric piano and pads.", V { { P::vInvert, 0 }, { P::vRate, 0.12 } } + both(P::vIntL, 0.6) + both(P::vResL, 0.45));
    add("Resonant Sweep", c, "Full resonance of the original circuit, triangle wave.", V { { P::vWave, 1 }, { P::vRate, 0.08 } } + both(P::vResL, 1.0) + both(P::vIntL, 0.75));
    add("Fast Shimmer", c, "Quick shallow movement, close to a rotating speaker.", V { { P::vRate, 5.5 } } + both(P::vIntL, 0.22) + both(P::vShiftL, 0.6));
    add("Saw Riser", c, "Sawtooth sweep that climbs and resets.", V { { P::vWave, 2 }, { P::vRate, 0.25 }, { P::vInvert, 0 } } + both(P::vShiftL, 0.7) + both(P::vIntL, 0.9) + both(P::vResL, 0.6));

    c = "Classic Phase";
    add("Four Stage Script", c, "Short network, half wet, no feedback: soft and vocal.", matrix(SER, 600, 0, 0.5) + V { { P::mode, kEx }, { P::vOn, 0 }, { P::mxStages, 2 }, { P::mxStereo, 0 } } + lfo(1, SINE, 0.4) + route(1, S::Lfo1, P::mxFreq, 0.18));
    add("Twelve Stage Velvet", c, "Many shallow notches with a wide stereo offset.", matrix(SER, 900, 0.35, 0.5) + V { { P::mode, kEx }, { P::vOn, 0 }, { P::mxStages, 12 }, { P::mxSpread, 2 }, { P::mxStereo, 1 } } + lfo(1, TRI, 0.09) + route(1, S::Lfo1, P::mxFreq, 0.2));
    add("Envelope Phase", c, "Playing harder opens the phaser. For guitar, bass and clavinet.", matrix(SER, 350, 0.65, 0.5) + V { { P::mode, kEx }, { P::vOn, 0 }, { P::mxStages, 3 }, { P::envRelease, 220 }, { P::envGain, 14 } } + route(1, S::Envelope, P::mxFreq, 0.45));
    add("Tempo Steps", c, "Sixteenth-note phase pattern locked to the song.", matrix(SER, 800, 0.7, 0.5) + V { { P::mode, kEx }, { P::vOn, 0 }, { P::sqSync, 8 }, { P::sqGlide, 0.15 } } + route(1, S::Steps, P::mxFreq, 0.28));

    c = "Experimental Piano";
    add("Piano to Orchestra", c, "Over 40 s a chord gains movement, colour and width until it becomes an ensemble. Starts on the first note.",
        V { { P::mode, kHy } } + both(P::vIntL, 0.3) + both(P::vResL, 0.35) + matrix(PAR, 900, 0.5, 0.0) + reson(HARM, 130.8, 6, 0.0) + V { { P::rsDamping, 0.45 }, { P::pdOn, 1 }, { P::pdMix, 0 }, { P::pdWarp, 0.35 }, { P::pdRate, 3 } }
        + space(1.0, 0.0, 0.05, 0.1) + timeline(40, 4, 2) + lfo(1, SMOOTH, 0.3) + route(1, S::Lfo1, P::mxFreq, 0.2),
        { { P::mxMix, { { 0, 0 }, { 10, 0.1, EXP }, { 25, 0.5 }, { 40, 0.6 } } }, { P::rsMix, { { 0, 0 }, { 12, 0, BEZ, 0.4 }, { 30, 0.55 } } }, { P::pdMix, { { 0, 0 }, { 18, 0 }, { 34, 0.45 } } },
          { P::spWidth, { { 0, 1 }, { 15, 1.1 }, { 40, 1.8 } } }, { P::spDecorr, { { 0, 0.05 }, { 40, 0.8 } } } });
    add("Sympathetic Strings", c, "Stiff-string resonances answer every note.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.55 }, { P::rsDamping, 0.35 }, { P::rsDetune, 0.5 } } + reson(INHARM, 65.4, 9, 0.35) + space(1.4, 0.05, 0.07, 0.4));
    add("Broken Hammer", c, "Attacks bend in phase while the sustain stays clear.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::pdOn, 1 }, { P::pdAmount, 0.35 }, { P::pdWarp, 0.7 }, { P::pdFold, 0.4 }, { P::pdMix, 0.7 }, { P::trDecay, 500 } } + matrix(SER, 1200, 0.4, 0.35) + route(1, S::Transient, P::pdAmount, 0.6) + route(2, S::Transient, P::mxFreq, -0.3));

    c = "Metallic";
    add("Struck Cathedral", c, "One hit grows into a 30 s metal structure: attack, bloom, expansion, long decay. Re-triggers on each strike.",
        V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.75 }, { P::rsFeedback, 0.6 }, { P::rsDamping, 0.15 }, { P::rsDensity, 30 }, { P::mxTwist, 0.35 }, { P::mxTime, 9 }, { P::gfAmount, 0.35 }, { P::gfTime, 320 } }
        + reson(METAL, 92, 28, 0.8) + matrix(MATRIX, 1400, 0.8, 0.4) + space(1.2, 0.15, 0.06, 0.4) + timeline(30, 4, 2) + lfo(1, SMOOTH, 0.12) + route(1, S::Lfo1, P::mxFreq, 0.25),
        { { P::rsMix, { { 0, 0.35 }, { 4, 0.8, BEZ, 0.3 }, { 30, 0.95 } } }, { P::rsFeedback, { { 0, 0.1 }, { 12, 0.8, SR, -0.6 }, { 30, 0.5 } } }, { P::mxTwist, { { 0, 0 }, { 30, 0.9 } } },
          { P::gfAmount, { { 0, 0.1 }, { 15, 0.6 }, { 30, 0.3 } } }, { P::spWidth, { { 0, 0.6 }, { 20, 1.9 }, { 30, 1.5 } } } });
    add("Bronze Bells", c, "Tuned bell partials with slow beating.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.65 }, { P::rsDamping, 0.2 }, { P::rsDensity, 14 }, { P::rsDetune, 0.6 } } + reson(BELL, 220, 14, 0.6) + space(1.3, 0.1, 0.08, 0.3));
    add("Gong Bloom", c, "Energy climbs from low to high modes after the hit.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.8 }, { P::rsFeedback, 0.95 }, { P::rsDamping, 0.12 }, { P::rsDensity, 32 }, { P::rsStretch, -0.12 } } + reson(METAL, 58, 22, 0.75) + space(1.5, 0.1, 0.05, 0.5));
    add("Comb Foil", c, "Thin metallic comb resonances that shiver.", matrix(CROSS, 2200, 0.9, 0.6) + V { { P::mode, kEx }, { P::vOn, 0 }, { P::mxTime, 2.4 }, { P::mxStereo, 0.8 }, { P::mxLowCut, 200 } } + lfo(1, RANDOM, 2) + route(1, S::Lfo1, P::mxTime, 0.05) + route(2, S::Lfo1, P::mxFreq, 0.12));

    c = "Industrial";
    add("Turbine Hall", c, "Turns noise into heavy machine resonances that keep changing.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.25 }, { P::rsFeedback, 0.5 }, { P::rsDensity, 24 }, { P::mxTime, 14 }, { P::gfAmount, 0.3 }, { P::gfTime, 90 } }
        + reson(INDUS, 48, 5, 0.9) + matrix(RECUR, 300, 0.85, 0.5) + space(1.3, 0.2, 0.04, 0.3) + evolve(12, 0.6, 0.4, 0.5, 0.2));
    add("Servo Pattern", c, "Stepped motor movement locked to eighth notes.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::pdOn, 1 }, { P::pdRate, 120 }, { P::pdDepth, 0.7 }, { P::pdMix, 0.7 }, { P::sqSync, 7 }, { P::sqGlide, 0.05 } } + matrix(DUAL, 500, -0.85, 0.6) + route(1, S::Steps, P::mxFreq, 0.4) + route(2, S::Steps, P::pdRate, 0.3));
    add("Pressure Valve", c, "Envelope opens a screaming, bounded feedback path.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::mxTime, 5 }, { P::mxHighCut, 6000 }, { P::envGain, 18 }, { P::envRelease, 700 } } + matrix(RECUR, 240, 0.6, 0.65) + route(1, S::Envelope, P::mxFeedback, 0.35) + route(2, S::Envelope, P::mxFreq, 0.3) + reson(INDUS, 75, 1.5, 0.4));

    c = "Drones";
    add("Noise Becomes Drone", c, "Feed noise or a field recording; over 60 s it condenses into a deep chord, then moves for ever.",
        V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.1 }, { P::rsDamping, 0.5 }, { P::rsDensity, 16 }, { P::gfAmount, 0.4 }, { P::gfTime, 600 }, { P::gfTone, 2500 } } + reson(HARM, 55, 12, 0.0) + matrix(MATRIX, 400, 0.7, 0.3) + space(1.4, 0.2, 0.03, 0.6) + evolve(15, 0.4, 0.7, 0.35, 1.0) + timeline(60, 4, 0),
        { { P::rsMix, { { 0, 0.3 }, { 25, 0.9, LOGC }, { 60, 1 } } }, { P::rsDecay, { { 0, 0.3 }, { 60, 18 } } }, { P::rsDensity, { { 0, 30 }, { 60, 10 } } } });
    add("Frozen Choir Bed", c, "Hold SPECTRAL FREEZE on any sound: it sustains and drifts for ever.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::sfLevel, 0.8 }, { P::sfInput, 0.5 }, { P::sfBlur, 0.05 }, { P::sfMotion, 0.35 } } + matrix(PAR, 700, 0.5, 0.5) + space(1.5, 0.15, 0.03, 0.7) + lfo(1, SMOOTH, 0.1) + route(1, S::Lfo1, P::mxFreq, 0.3));
    add("Golden Lattice", c, "Inharmonic drone built on golden-ratio partials.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.3 }, { P::rsFeedback, 0.7 }, { P::rsDamping, 0.4 }, { P::rsDetune, 1 } } + reson(EXPER, 41, 20, 0.85) + matrix(MATRIX, 260, 0.75, 0.4) + evolve(20, 0.5, 0.5, 0.5, 0.3) + space(1.4, 0.3, 0.02, 0.5));

    c = "Cinematic";
    add("One Sound, One Scene", c, "A single short sound becomes a 60 s composition in five stages. Starts on the attack.",
        V { { P::mode, kEx }, { P::vOn, 1 }, { P::rsResonance, 0.8 }, { P::rsDamping, 0.25 }, { P::rsFeedback, 0.4 }, { P::mxTime, 20 }, { P::gfTime, 480 }, { P::pdOn, 1 }, { P::pdMix, 0 }, { P::pdWarp, 0.5 }, { P::pdDepth, 0.4 }, { P::pdRate, 90 } } + both(P::vResL, 0.5)
        + reson(BELL, 110, 40, 0.5) + matrix(MATRIX, 800, 0.85, 0.3) + space(1.0, 0.1, 0.05, 0.3) + evolve(10, 0.5, 0.5, 0.4, 0.9) + timeline(60, 4, 2),
        { { P::rsMix, { { 0, 0.25 }, { 12, 0.7 }, { 60, 0.95 } } }, { P::gfAmount, { { 0, 0 }, { 15, 0.3 }, { 40, 0.75 }, { 60, 0.5 } } }, { P::pdMix, { { 0, 0 }, { 25, 0 }, { 38, 0.6 }, { 50, 0.1 }, { 60, 0 } } },
          { P::mxTwist, { { 0, 0.1, SR, -0.3 }, { 60, 0.9 } } }, { P::spWidth, { { 0, 0.5 }, { 30, 1.6 }, { 60, 2 } } }, { P::spOrbit, { { 0, 0 }, { 30, 0.15 }, { 60, 0.5 } } } });
    add("Thirty Second Collapse", c, "Natural at first, dense and unstable at 25 s, then dissolves. Press START.",
        V { { P::mode, kEx }, { P::vOn, 1 }, { P::pdOn, 1 }, { P::pdMix, 0 }, { P::pdWarp, 0.8 }, { P::pdFold, 0.5 }, { P::rsDamping, 0.3 }, { P::rsResonance, 0.5 } } + reson(METAL, 80, 10, 0) + matrix(CROSS, 700, 0.3, 0) + space(1, 0, 0.3, 0) + timeline(30, 4, 0) + lfo(1, SMOOTH, 1) + route(1, S::Lfo1, P::mxFreq, 0.3),
        { { P::mxMix, { { 0, 0 }, { 5, 0.05 }, { 10, 0.5 }, { 30, 0.6 } } }, { P::mxFeedback, { { 0, 0.2 }, { 10, 0.4 }, { 15, 0.9 }, { 25, 0.95 }, { 30, 0.6 } } }, { P::rsMix, { { 0, 0 }, { 14, 0 }, { 20, 0.5 }, { 30, 0.95 } } },
          { P::pdMix, { { 0, 0 }, { 19, 0, EXP }, { 25, 0.9 }, { 30, 0.1 } } }, { P::spWidth, { { 0, 1 }, { 15, 1 }, { 20, 1.9 }, { 30, 1.7 } } }, { P::spOrbit, { { 0, 0 }, { 19, 0 }, { 25, 0.9 }, { 30, 0.2 } } } });
    add("Rising Tension", c, "Eight-second loop: pitch, resonance and width climb, then snap back.", V { { P::mode, kHy } } + matrix(SER, 200, 0.6, 0.6) + reson(EXPER, 60, 2, 0.35) + space(1.2, 0.1, 0.2, 0.3) + timeline(8, 1, 0),
        { { P::mxFreq, { { 0, 120, EXP }, { 7.8, 6000 }, { 8, 120 } } }, { P::mxFeedback, { { 0, 0.3 }, { 7.8, 0.93 }, { 8, 0.3 } } }, { P::rsFreq, { { 0, 40, EXP, -0.5 }, { 7.8, 640 }, { 8, 40 } } } });

    c = "Vocal";
    add("Ghost Choir", c, "One voice becomes several drifting layers.", V { { P::mode, kHy }, { P::rsResonance, 0.2 }, { P::rsDamping, 0.5 }, { P::mxTime, 31 }, { P::mxStereo, 1.5 }, { P::gfAmount, 0.3 }, { P::gfTime, 230 }, { P::gfCross, 0.6 } } + both(P::vIntL, 0.35) + matrix(MATRIX, 1100, 0.6, 0.55) + reson(HARM, 220, 1.2, 0.25) + space(1.6, 0.1, 0.09, 0.8) + lfo(1, SMOOTH, 0.5) + route(1, S::Lfo1, P::mxTime, 0.03) + route(2, S::Lfo1, P::mxFreq, 0.2));
    add("Alien Consonants", c, "Transients and sibilants fold, vowels stay readable.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::pdOn, 1 }, { P::pdAmount, 0.45 }, { P::pdRate, 45 }, { P::pdDepth, 0.5 }, { P::pdFold, 0.3 }, { P::pdMix, 0.65 }, { P::outGain, 6 } } + matrix(DUAL, 900, 0.75, 0.5) + route(1, S::Envelope, P::pdTension, 0.35) + route(2, S::Transient, P::pdFold, 0.6));
    add("Metal Throat", c, "Formant-like resonances around the voice.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::rsResonance, 0.1 }, { P::rsDamping, 0.15 }, { P::rsDensity, 12 } } + reson(METAL, 180, 0.25, 0.7) + matrix(PAR, 1500, 0.7, 0.4) + lfo(1, SINE, 0.15) + route(1, S::Lfo1, P::rsFreq, 0.1));

    c = "Spatial";
    add("Slow Orbit", c, "The image rotates slowly; bass stays in the centre.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::spDiverge, 0.5 }, { P::spBass, 140 } } + space(1.4, 0.45, 0.06, 0.35));
    add("Mono to Panorama", c, "Phase decorrelation widens a mono source and folds down cleanly.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::spDiverge, 0.0 }, { P::spBass, 160 } } + space(1.3, 0, 0.1, 0.9));
    add("Unequal Ears", c, "Left and right drift at different speeds with cross-feedback.", V { { P::mode, kHy }, { P::spAsym, 1 }, { P::spDiverge, 1 }, { P::spCross, 0.55 } } + both(P::vIntL, 0.4) + space(1.3, 0.1, 0.25, 0.3));

    c = "Extreme";
    add("Phase Meltdown", c, "Everything feeds everything. Loud by design, kept in check by the limiter.", V { { P::mode, kEx }, { P::vOn, 1 }, { P::pdOn, 1 }, { P::pdAmount, 1 }, { P::pdWarp, 0.9 }, { P::pdFold, 0.8 }, { P::pdFeedback, 0.7 }, { P::pdRate, 300 }, { P::pdDepth, 0.6 }, { P::gfAmount, 0.8 }, { P::gfTime, 60 }, { P::mxTime, 7 }, { P::outGain, -6 } } + matrix(MATRIX, 600, 0.95, 0.7) + space(1.8, 0.6, 0.7, 0.5) + evolve(3, 1, 0.1, 0.9, 0));
    add("Random Machine", c, "Sample & hold jumps through routings, frequencies and time.", V { { P::mode, kEx }, { P::vOn, 0 }, { P::pdOn, 1 }, { P::pdDepth, 0.6 }, { P::pdMix, 0.6 }, { P::outGain, 6 } } + matrix(RECUR, 900, 0.88, 0.65) + lfo(1, SH, 7) + lfo(2, SH, 3) + route(1, S::Lfo1, P::mxFreq, 0.4) + route(2, S::Lfo2, P::mxTime, 0.35) + route(3, S::Lfo2, P::pdRate, 0.4) + evolve(2, 1, 0, 1, 0));
    add("Black Hole", c, "The loop swallows the input and never quite lets go.", V { { P::mode, kEx }, { P::vOn, 1 }, { P::gfAmount, 0.95 }, { P::gfTime, 850 }, { P::gfTone, 3000 }, { P::gfCross, 0.5 }, { P::rsResonance, 0.4 }, { P::rsDamping, 0.6 }, { P::rsFeedback, 0.8 } } + reson(INDUS, 36, 15, 0.6) + matrix(CROSS, 180, -0.9, 0.5) + space(1.6, 0.5, 0.05, 0.6) + lfo(1, RANDOM, 0.4) + route(1, S::Lfo1, P::gfTime, 0.08));
    return p;
}
} // namespace

const std::vector<FactoryPreset>& factoryPresets() { static const auto all = build(); return all; }

bool isSessionParam(int i) noexcept { return i == P::bypass || i == P::mono || i == P::oversample; }

void applyPreset(const FactoryPreset& f, const std::function<void(int, double)>& set) {
    std::array<double, kNumParams> v;
    for (int i = 0; i < kNumParams; ++i) v[static_cast<std::size_t>(i)] = paramInfo(i).def;
    for (const auto& [i, x] : f.values) v[static_cast<std::size_t>(i)] = x;
    for (int i = 0; i < kNumParams; ++i) if (!isSessionParam(i)) set(i, v[static_cast<std::size_t>(i)]);
}

Timeline presetTimeline(const FactoryPreset& f) {
    Timeline t;
    double length = paramInfo(P::tdLength).def;
    for (const auto& [i, x] : f.values) if (i == P::tdLength) length = x;
    for (std::size_t k = 0; k < std::min(f.lanes.size(), t.lane.size()); ++k) {
        auto& lane = t.lane[k];
        lane.param = f.lanes[k].param;
        const auto info = paramInfo(lane.param);
        for (const auto& q : f.lanes[k].points)
            lane.insert({ static_cast<float>(q.seconds / length), static_cast<float>(toNorm(info, q.value)), q.curve, static_cast<float>(q.bend) });
    }
    return t;
}

} // namespace polar
