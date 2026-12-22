#include "GUI/Page.h"

using namespace polar;

ExperimentalPage::ExperimentalPage(PolarAudioProcessor& processor) : Page(processor) {
    constexpr int W = 492, H = 210, X2 = 504, D = 44; constexpr int cw = 73, ch = 90;
    section(0, 0, W, H, "RESONATOR");
    add<Lever>({ 28, 26, 60, 74 }, p, P::rsOn, "ON"); add<Choice>({ 8, 116, 104, 42 }, p, P::rsType, "MODEL");
    knobs({ { P::rsFreq, "FREQUENCY" }, { P::rsResonance, "RESONANCE" }, { P::rsDecay, "DECAY" }, { P::rsDamping, "DAMPING" }, { P::rsFeedback, "FEEDBACK" },
            { P::rsStretch, "STRETCH" }, { P::rsDensity, "DENSITY" }, { P::rsDetune, "DETUNE" }, { P::rsMix, "MIX" } }, 118, 24, 5, cw, ch, D);

    section(X2, 0, W, H, "PHASE DISTORTION");
    add<Lever>({ X2 + 28, 26, 60, 74 }, p, P::pdOn, "ON"); knob(P::pdAmount, "AMOUNT", X2 + 58, 112, 48, 90);
    knobs({ { P::pdWarp, "WARP" }, { P::pdFold, "FOLD" }, { P::pdAsym, "ASYMMETRY" }, { P::pdDensity, "DENSITY" }, { P::pdTension, "TENSION" },
            { P::pdRate, "MOD RATE" }, { P::pdDepth, "MOD DEPTH" }, { P::pdFeedback, "FEEDBACK" }, { P::pdMix, "MIX" } }, X2 + 118, 24, 5, cw, ch, D);

    section(0, 218, W, H, "PHASE FREEZE");
    add<Lever>({ 28, 244, 60, 74 }, p, P::fzHold, "HOLD", false, theme::ice);
    decorate([](juce::Graphics& g) { theme::label(g, "Captures the network,", { 6, 336, 110, 14 }, 10.5f, theme::dim); theme::label(g, "not the audio.", { 6, 350, 110, 14 }, 10.5f, theme::dim); });
    knobs({ { P::fzMorph, "MORPH" }, { P::fzFreq, "FREQ MORPH" }, { P::fzSpread, "SPREAD" }, { P::fzReso, "RESONANCE" }, { P::fzFeedback, "FEEDBACK" },
            { P::fzSpectral, "SPECTRAL POS" }, { P::fzStereo, "STEREO POS" } }, 118, 242, 5, cw, ch, D);

    section(X2, 218, W, H, "SPECTRAL FREEZE");
    add<Lever>({ X2 + 28, 244, 60, 74 }, p, P::sfHold, "HOLD", false, theme::ice);
    decorate([](juce::Graphics& g) { theme::label(g, "Sustains the sound", { 510, 336, 110, 14 }, 10.5f, theme::dim); theme::label(g, "you hear now.", { 510, 350, 110, 14 }, 10.5f, theme::dim); });
    knobs({ { P::sfLevel, "LEVEL" }, { P::sfInput, "LIVE INPUT" }, { P::sfShift, "SHIFT" }, { P::sfBlur, "BLUR" }, { P::sfMotion, "MOTION" } }, X2 + 118, 264, 5, cw, ch, 50);

    section(0, 436, W, H, "SPATIAL PHASE");
    add<Lever>({ 28, 462, 60, 74 }, p, P::spOn, "ON"); add<Lever>({ 28, 552, 60, 74 }, p, P::spInvert, "INVERT R", false, theme::ice);
    knobs({ { P::spWidth, "WIDTH" }, { P::spRotate, "ROTATION" }, { P::spOrbit, "ORBIT" }, { P::spRate, "ORBIT RATE" }, { P::spDiverge, "DIVERGENCE" },
            { P::spDecorr, "DECORRELATE" }, { P::spCross, "CROSS FB" }, { P::spAsym, "ASYM MOD" }, { P::spBass, "MONO BASS" }, { P::spMix, "MIX" } }, 118, 460, 5, cw, ch, D);

    section(X2, 436, W, H, "PHASE EVOLUTION");
    add<Lever>({ X2 + 28, 462, 60, 74 }, p, P::evOn, "ON");
    add<Push>({ X2 + 10, 554, 100, 28 }, "KEEP STATE", [this] { p.captureEvolution(); }); add<Choice>({ X2 + 10, 588, 100, 40 }, p, P::evSeed, "SEED");
    knobs({ { P::evSpeed, "SPEED" }, { P::evLength, "LENGTH" }, { P::evComplex, "COMPLEXITY" }, { P::evHarmonic, "HARMONICITY" },
            { P::evRandom, "RANDOMNESS" }, { P::evStable, "STABILITY" }, { P::evMutate, "MUTATION" }, { P::evRepeat, "REPEAT" } }, X2 + 120, 460, 4, 91, ch, D);
}
