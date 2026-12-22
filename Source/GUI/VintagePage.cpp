#include "GUI/Page.h"
#include "Plugin/ParameterLayout.h"
#include "ph830/Calibration.h"
#include "ph830/Lfo.h"

using namespace polar;

VintagePage::VintagePage(PolarAudioProcessor& processor) : Page(processor) {
    Knob::Marks hz;
    for (auto [f, s] : { std::pair<double, const char*> { 30, "30" }, { 60, "60" }, { 100, "100" }, { 200, "200" }, { 400, "400" }, { 1000, "1k" }, { 2000, "2k" }, { 4000, "4k" }, { 6000, "6k" }, { 10000, "10k" } }) hz.push_back({ ph830::cal::hzToKnob(f), s });
    Knob::Marks ten; for (int i = 0; i <= 10; ++i) ten.push_back({ i / 10.0, juce::String(i) });

    for (int c = 0; c < 2; ++c) {
        const int x = c == 0 ? 0 : 636, d = c * (P::vPhaseR - P::vPhaseL);
        section(x, 0, 360, 646, c == 0 ? "LEFT CHANNEL" : "RIGHT CHANNEL");
        knob(P::vShiftL + d, "SHIFT FREQUENCY", x + 180, 28, 136, 240, hz);
        auto& readout = add<Canvas>({ x + 130, 262, 100, 26 });
        readout.draw = [this, c](juce::Graphics& g, juce::Rectangle<float> r) {
            theme::displayGlass(g, r.reduced(2)); g.setFont(theme::mono(14)); g.setColour(theme::displayText);
            const float f = p.engine.telemetry.shiftHz[static_cast<std::size_t>(c)].load();
            const bool on = juce::roundToInt(p.plain(P::mode)) < 2 || isOn(P::vOn);
            g.drawText(! on || f < 1.0f ? juce::String("OFF") : f >= 1000 ? juce::String(f / 1000, 2) + " kHz" : juce::String(juce::roundToInt(f)) + " Hz", r, juce::Justification::centred);
        };
        knob(P::vIntL + d, "INTENSITY", x + 98, 304, 84, 160, ten);
        knob(P::vResL + d, "RESONANCE", x + 262, 304, 84, 160, ten);
        add<Lever>({ x + 24, 520, 118, 92 }, p, P::vPhaseL + d, "PHASE", true);
        add<Lever>({ x + 146, 520, 96, 92 }, p, P::vInL + d, "INPUT LEVEL", true);
        add<Lever>({ x + 250, 520, 96, 92 }, p, P::vOutL + d, "OUTPUT LEVEL", true);
    }
    section(372, 0, 252, 646, "LFO");
    auto shape = std::make_shared<ph830::Lfo>();
    auto& scope = add<Canvas>({ 384, 24, 228, 120 });
    scope.draw = [this, shape](juce::Graphics& g, juce::Rectangle<float> r) {
        r = r.reduced(3); g.setColour(theme::pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 4); g.setColour(juce::Colour(0xff0f211c)); g.fillRoundedRectangle(r, 3);
        const auto wave = static_cast<ph830::Waveform>(juce::roundToInt(p.plain(P::vWave)));
        const bool inv = isOn(P::vInvert); const float phase = p.engine.telemetry.vintagePhase.load();
        auto f = r.reduced(8, 12);
        g.setColour(theme::pineLight.withAlpha(0.2f)); for (int i = 0; i <= 4; ++i) g.drawVerticalLine(juce::roundToInt(f.getX() + f.getWidth() * static_cast<float>(i) / 4), f.getY(), f.getBottom()); g.drawHorizontalLine(juce::roundToInt(f.getCentreY()), f.getX(), f.getRight());
        for (int c = 1; c >= 0; --c) {
            auto y = [&](float t) { const auto v = static_cast<float>(shape->shape(t, 0, wave, ph830::ExtraWave::Off)); return f.getCentreY() - (c == 1 && inv ? -v : v) * f.getHeight() * 0.5f; };
            juce::Path path; for (int i = 0; i <= 120; ++i) { const float t = static_cast<float>(i) / 120.0f * 0.9999f; const juce::Point<float> q(f.getX() + t * f.getWidth(), y(t)); if (i == 0) path.startNewSubPath(q); else path.lineTo(q); }
            const auto colour = c == 0 ? theme::amber : juce::Colour(0xff8fd8ff); g.setColour(colour); g.strokePath(path, juce::PathStrokeType(1.6f));
            g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre({ f.getX() + phase * f.getWidth(), y(phase) }));
        }
        theme::label(g, "LEFT", r.reduced(6, 2).withHeight(12), 10, theme::amber, juce::Justification::left); theme::label(g, "RIGHT", r.reduced(6, 2).withHeight(12), 10, juce::Colour(0xff8fd8ff), juce::Justification::right);
    };
    const auto rate = paramInfo(P::vRate); Knob::Marks marks;
    for (auto [f, s] : { std::pair<double, const char*> { 0.016, ".016" }, { 0.03, ".03" }, { 0.1, ".1" }, { 0.3, ".3" }, { 1, "1" }, { 3, "3" }, { 10, "10" } }) marks.push_back({ toNorm(rate, f), s });
    knob(P::vRate, "SWEEP SPEED  Hz", 498, 156, 108, 220, marks);
    add<Lever>({ 398, 372, 106, 100 }, p, P::vWave, "WAVEFORM", true);
    add<Lever>({ 516, 372, 96, 100 }, p, P::vInvert, "INVERTER R", true);
    add<Push>({ 418, 492, 160, 34 }, "TRIG", [this] { p.trigger(); });
    add<Lever>({ 466, 548, 64, 74 }, p, P::vOn, "PH-830");
}
