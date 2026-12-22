#include "GUI/Page.h"
#include "Plugin/ParameterLayout.h"

using namespace polar;

static void screen(juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(theme::pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 4); g.setColour(juce::Colour(0xff0f211c)); g.fillRoundedRectangle(r, 3); }

MotionPage::MotionPage(PolarAudioProcessor& processor) : Page(processor) {
    // Four LFOs
    for (int n = 0; n < kNumLfos; ++n) {
        const int x = n * 251, b = P::l1Type + n * kLfoStride, d = b - P::l1Type;
        section(x, 0, 243, 204, "LFO " + juce::String(n + 1));
        add<Choice>({ x + 8, 16, 112, 40 }, p, P::l1Type + d, "SHAPE");
        add<Choice>({ x + 122, 16, 56, 40 }, p, P::l1Sync + d, "SYNC");
        add<Choice>({ x + 180, 16, 56, 40 }, p, P::l1Trig + d, "TRIG");
        auto history = std::make_shared<std::array<float, 110>>(); history->fill(0);
        auto& scope = add<Canvas>({ x + 8, 58, 228, 62 });
        scope.changed = [this, history, n] { std::rotate(history->begin(), history->begin() + 1, history->end()); history->back() = p.engine.telemetry.source[static_cast<std::size_t>(n + 1)].load(); return true; };
        scope.draw = [history](juce::Graphics& g, juce::Rectangle<float> r) {
            screen(g, r = r.reduced(3)); const auto f = r.reduced(4, 6); g.setColour(theme::pineLight.withAlpha(0.2f)); g.drawHorizontalLine(juce::roundToInt(f.getCentreY()), f.getX(), f.getRight());
            juce::Path q; for (std::size_t i = 0; i < history->size(); ++i) { const juce::Point<float> a(f.getX() + f.getWidth() * static_cast<float>(i) / 109.0f, f.getCentreY() - (*history)[i] * f.getHeight() * 0.5f); if (i == 0) q.startNewSubPath(a); else q.lineTo(a); }
            g.setColour(theme::mint); g.strokePath(q, juce::PathStrokeType(1.5f)); };
        knobs({ { P::l1Rate + d, "RATE" }, { P::l1Depth + d, "DEPTH" }, { P::l1Phase + d, "PHASE" }, { P::l1Offset + d, "OFFSET" }, { P::l1Shape + d, "BEND" } }, x + 6, 130, 5, 46, 66, 32);
    }
    // Followers
    section(0, 212, 246, 164, "ENVELOPE / TRANSIENT");
    knobs({ { P::envAttack, "ATTACK" }, { P::envRelease, "RELEASE" }, { P::envGain, "GAIN" }, { P::trSense, "SENSE" }, { P::trDecay, "TR. DECAY" } }, 8, 232, 3, 76, 68, 34);
    auto& meters = add<Canvas>({ 164, 304, 72, 62 });
    meters.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { screen(g, r = r.reduced(4)); const float e = p.engine.telemetry.source[5].load(), t = p.engine.telemetry.source[6].load();
        for (int k = 0; k < 2; ++k) { auto b = r.reduced(6, 5).withTrimmedBottom(10); b = k == 0 ? b.removeFromLeft(18) : b.removeFromRight(18); g.setColour(theme::pineLight.withAlpha(0.15f)); g.fillRect(b); g.setColour(k == 0 ? theme::mint : theme::amber); g.fillRect(b.removeFromBottom(b.getHeight() * juce::jlimit(0.0f, 1.0f, k == 0 ? e : t))); }
        theme::label(g, "ENV    TR", r.removeFromBottom(13), 9, theme::dim); };
    // Step sequencer
    section(254, 212, 400, 164, "STEP SEQUENCER");
    auto& steps = add<Canvas>({ 264, 230, 296, 136 });
    steps.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { screen(g, r = r.reduced(3)); const auto f = r.reduced(4); const float w = f.getWidth() / 16; const int len = juce::roundToInt(p.plain(P::sqLength)), at = p.engine.telemetry.step.load();
        for (int i = 0; i < 16; ++i) { const float v = p.plain(P::step1 + i), x = f.getX() + w * static_cast<float>(i), mid = f.getCentreY(), y = mid - v * f.getHeight() * 0.48f; if (i == at) { g.setColour(theme::pineLight.withAlpha(0.18f)); g.fillRect(x, f.getY(), w, f.getHeight()); }
            g.setColour((i == at ? theme::amber : theme::mint).withAlpha(i < len ? 0.9f : 0.2f)); g.fillRect(juce::Rectangle<float>::leftTopRightBottom(x + 2, juce::jmin(mid, y) - 1, x + w - 2, juce::jmax(mid, y) + 1)); } };
    auto edit = [this, &steps](const juce::MouseEvent& e) { const auto f = steps.getLocalBounds().toFloat().reduced(7); const int i = static_cast<int>((e.position.x - f.getX()) / f.getWidth() * 16); if (i >= 0 && i < 16) p.setPlain(P::step1 + i, e.mods.isPopupMenu() ? 0.0 : juce::jlimit(-1.0f, 1.0f, (f.getCentreY() - e.position.y) / (f.getHeight() * 0.48f))); steps.repaint(); };
    steps.click = edit; steps.drag = edit;
    knobs({ { P::sqRate, "RATE" }, { P::sqGlide, "GLIDE" } }, 562, 230, 2, 44, 66, 32);
    add<Choice>({ 566, 296, 80, 36 }, p, P::sqSync, "SYNC"); add<Choice>({ 566, 332, 80, 36 }, p, P::sqLength, "LENGTH");
    // Motion recorder
    section(662, 212, 334, 164, "MOTION RECORDER");
    add<Push>({ 672, 232, 76, 28 }, "REC", [this] { if (p.isRecording()) p.stopRecording(); else p.startRecording(); }, [this] { return p.isRecording(); }, juce::Colour(0xffff6a4d));
    add<Push>({ 750, 232, 76, 28 }, "PLAY", [this] { p.setPlain(P::mrPlay, isOn(P::mrPlay) ? 0 : 1); }, [this] { return isOn(P::mrPlay); });
    add<Push>({ 828, 232, 66, 28 }, "CLEAR", [this] { p.clearRecording(); });
    add<Choice>({ 896, 225, 92, 36 }, p, P::mrMode, "MODE");
    auto& tracks = add<Canvas>({ 672, 262, 150, 106 });
    tracks.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { screen(g, r = r.reduced(3)); r = r.reduced(6, 4); const auto& m = p.motion(); const bool rec = p.isRecording();
        theme::label(g, rec ? "RECORDING  " + juce::String(p.recordedSamples() / 50.0, 1) + " s" : (m.length > 1 ? juce::String(m.length / 50.0, 1) + " s RECORDED" : juce::String("PRESS REC, MOVE KNOBS")), r.removeFromTop(18), 10, rec ? theme::amber : theme::dim, juce::Justification::left);
        for (std::size_t k = 0; k < 4; ++k) theme::label(g, juce::String(k + 1) + "  " + (m.param[k] >= 0 ? juce::String(table::kRaw[m.param[k]].name) : juce::String("-")), r.removeFromTop(18), 11, theme::text, juce::Justification::left); };
    knobs({ { P::mrSpeed, "SPEED" }, { P::mrDepth, "DEPTH" }, { P::mrSmooth, "SMOOTH" } }, 824, 264, 3, 55, 66, 32);
    add<Choice>({ 838, 330, 140, 36 }, p, P::mrQuant, "QUANTIZE");
    // Modulation matrix
    section(0, 384, 996, 262, "MODULATION MATRIX");
    for (int r = 0; r < kNumRoutes; ++r) {
        const int x = r < 8 ? 10 : 506, y = 404 + 29 * (r % 8), b = P::m1Src + 3 * r;
        decorate([x, y, r](juce::Graphics& g) { theme::label(g, juce::String(r + 1), { static_cast<float>(x), static_cast<float>(y), 20, 28 }, 11, theme::dim); });
        add<Choice>({ x + 22, y, 98, 28 }, p, b, ""); add<Choice>({ x + 122, y, 204, 28 }, p, b + 1, ""); add<AmountBar>({ x + 330, y, 146, 28 }, p, b + 2);
    }
}
