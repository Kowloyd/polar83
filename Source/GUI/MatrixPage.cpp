#include "GUI/Page.h"
#include "Plugin/ParameterLayout.h"

using namespace polar;

namespace {
const char* const kModuleNames[] = { "EMPTY", "PH-830", "PHASE MATRIX", "PHASE DIST.", "RESONATOR", "SPATIAL" };
int switchOf(Module m) { switch (m) { case Module::Vintage: return P::vOn; case Module::Matrix: return P::mxOn; case Module::Distortion: return P::pdOn; case Module::Resonator: return P::rsOn; case Module::Spatial: return P::spOn; default: return -1; } }

/** Draws the actual signal graph of the engine. A click switches a module on or off. */
class FlowView : public juce::Component, public Live {
public:
    explicit FlowView(PolarAudioProcessor& p) : p_(p) {}
    void refresh() override {
        juce::String key; for (int i : { P::mode, P::topology, P::slot1, P::slot2, P::slot3, P::slot4, P::slot5, P::vOn, P::mxOn, P::pdOn, P::rsOn, P::spOn, P::sfHold, P::fzHold }) key << juce::roundToInt(p_.plain(i)) << ',';
        key << (p_.plain(P::gfAmount) > 0.005f ? 1 : 0); if (key != key_) { key_ = key; repaint(); }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (const auto& [m, r] : boxes_) if (r.contains(e.position) && (m != Module::Vintage || mode() == Mode::Experimental)) { const int s = switchOf(m); p_.setPlain(s, p_.plain(s) < 0.5f ? 1 : 0); }
    }
    void paint(juce::Graphics& g) override {
        boxes_.clear();
        std::array<Module, kNumSlots> slots {}; for (int i = 0; i < kNumSlots; ++i) slots[static_cast<std::size_t>(i)] = static_cast<Module>(juce::roundToInt(p_.plain(P::slot1 + i)));
        const auto graph = Graph::build(mode(), static_cast<Topology>(juce::roundToInt(p_.plain(P::topology))), slots);
        const auto area = getLocalBounds().toFloat().reduced(62, 8);
        int columns = 0; for (int s = 0; s < graph.count; ++s) { int most = 1; for (int b = 0; b < graph.stage[static_cast<std::size_t>(s)].count; ++b) most = juce::jmax(most, graph.stage[static_cast<std::size_t>(s)].branch[static_cast<std::size_t>(b)].count); columns += most; }
        const float cw = juce::jmin(170.0f, area.getWidth() / static_cast<float>(juce::jmax(1, columns))), cy = area.getCentreY() - 6;
        const float x0 = area.getX(), used = cw * static_cast<float>(columns), start = x0 + 0.5f * (area.getWidth() - used);
        auto wire = [&g](juce::Point<float> a, juce::Point<float> b) { juce::Path w; const float m = 0.5f * (a.x + b.x); w.startNewSubPath(a); w.lineTo(m, a.y); w.lineTo(m, b.y); w.lineTo(b); g.setColour(theme::mint.withAlpha(0.8f)); g.strokePath(w, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved)); };
        auto port = [&](float x, const char* s) { theme::displayGlass(g, juce::Rectangle<float>(46, 24).withCentre({ x, cy })); theme::label(g, s, juce::Rectangle<float>(46, 24).withCentre({ x, cy }), 12, theme::displayText, juce::Justification::centred, true); };
        port(26, "IN"); port(static_cast<float>(getWidth()) - 26, "OUT");
        float x = start; std::vector<juce::Point<float>> ends { { 50, cy } };
        for (int s = 0; s < graph.count; ++s) {
            const auto& st = graph.stage[static_cast<std::size_t>(s)]; int most = 1; for (int b = 0; b < st.count; ++b) most = juce::jmax(most, st.branch[static_cast<std::size_t>(b)].count);
            std::vector<juce::Point<float>> next; const float rowH = juce::jmin(50.0f, (area.getHeight() - 14) / static_cast<float>(st.count));
            for (int b = 0; b < st.count; ++b) {
                const auto& br = st.branch[static_cast<std::size_t>(b)]; const float y = cy + (static_cast<float>(b) - 0.5f * static_cast<float>(st.count - 1)) * rowH;
                std::vector<juce::Point<float>> from = ends;
                for (int i = 0; i < br.count; ++i) {
                    const auto r = juce::Rectangle<float>(cw - 34, juce::jmin(38.0f, rowH - 6)).withCentre({ x + cw * (static_cast<float>(i) + 0.5f), y });
                    for (auto e : from) wire(e, { r.getX(), y });
                    box(g, br.module[static_cast<std::size_t>(i)], r); from = { { r.getRight(), y } };
                }
                if (br.count == 0) { for (auto e : from) wire(e, { x + 10, y }); wire({ x + 10, y }, { x + cw * static_cast<float>(most) - 10, y }); from = { { x + cw * static_cast<float>(most) - 10, y } }; }
                if (br.side != 0) theme::label(g, br.side < 0 ? "L" : "R", { x + cw * static_cast<float>(most) - 14, y - 16, 12, 12 }, 11, theme::amber);
                next.insert(next.end(), from.begin(), from.end());
            }
            ends = next; x += cw * static_cast<float>(most);
        }
        for (auto e : ends) wire(e, { static_cast<float>(getWidth()) - 50, cy });
        if (mode() != Mode::Vintage && p_.plain(P::gfAmount) > 0.005f) {
            const float y = static_cast<float>(getHeight()) - 7, a = 52, b = static_cast<float>(getWidth()) - 52; juce::Path w; w.startNewSubPath(b, cy); w.lineTo(b, y); w.lineTo(a, y); w.lineTo(a, cy);
            g.setColour(theme::amber); g.strokePath(w, juce::PathStrokeType(1.6f)); theme::label(g, "LOOP", { 0.5f * (a + b) - 24, y - 14, 48, 12 }, 10, theme::amber);
        }
    }
private:
    Mode mode() const { return static_cast<Mode>(juce::roundToInt(p_.plain(P::mode))); }
    void box(juce::Graphics& g, Module m, juce::Rectangle<float> r) {
        const bool on = (m == Module::Vintage && mode() != Mode::Experimental) || p_.plain(switchOf(m)) >= 0.5f; boxes_.push_back({ m, r });
        g.setColour(theme::pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 5);
        g.setGradientFill({ juce::Colour(on ? 0xff454b4a : 0xff2c403a), 0, r.getY(), juce::Colour(on ? 0xff1a1d1d : 0xff233832), 0, r.getBottom(), false }); g.fillRoundedRectangle(r, 4);
        theme::led(g, { r.getX() + 11, r.getCentreY() }, 3.2f, theme::mint, on);
        theme::label(g, kModuleNames[static_cast<int>(m)], r.withTrimmedLeft(20).withTrimmedRight(4), 11.5f, on ? theme::text : theme::dim.withAlpha(0.7f), juce::Justification::centred, true);
    }
    PolarAudioProcessor& p_; juce::String key_; std::vector<std::pair<Module, juce::Rectangle<float>>> boxes_;
};

/** The four all-pass lines, their feedback links and the resulting frequency response. */
MatrixSettings liveSettings(const PolarAudioProcessor& p) {
    Values v; for (int i = P::mxOn; i <= P::mxMix; ++i) v.v[static_cast<std::size_t>(i)] = toPlain(paramInfo(i), p.engine.telemetry.effective[static_cast<std::size_t>(i)].load());
    auto s = MatrixSettings::from(v); s.config = juce::jlimit(0, 5, juce::roundToInt(p.engine.telemetry.matrixConfig.load())); s.stages = juce::jmax(1, s.stages); s.freq = juce::jmax(30.0, s.freq); return s;
}
void screen(juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(theme::pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 4); g.setColour(juce::Colour(0xff0f211c)); g.fillRoundedRectangle(r, 3); }
void drawNetwork(juce::Graphics& g, juce::Rectangle<float> r, const MatrixSettings& s) {
    screen(g, r = r.reduced(3));
    const auto F = PhaseMatrix::links(s); const char* names[] = { "A", "B", "C", "D" }; std::array<juce::Point<float>, 4> c;
    for (int i = 0; i < 4; ++i) c[static_cast<std::size_t>(i)] = { r.getX() + r.getWidth() * (i % 2 ? 0.74f : 0.26f), r.getY() + r.getHeight() * (i < 2 ? 0.3f : 0.72f) };
    for (std::size_t to = 0; to < 4; ++to) for (std::size_t from = 0; from < 4; ++from) {
        const auto a = static_cast<float>(F[to][from]); if (std::abs(a) < 0.02f) continue;
        g.setColour((a > 0 ? theme::mint : theme::amber).withAlpha(juce::jmin(1.0f, 0.2f + std::abs(a)))); const float t = 0.8f + 2.6f * std::abs(a);
        if (to == from) { g.drawEllipse(juce::Rectangle<float>(24, 24).withCentre(c[to].translated(to % 2 ? 20.0f : -20.0f, 0)), t); continue; }
        const auto d = c[to] - c[from]; const float len = d.getDistanceFromOrigin(); const juce::Point<float> n(-d.y / len * 9, d.x / len * 9);
        juce::Path q; q.startNewSubPath(c[from]); q.quadraticTo((c[from] + c[to]) * 0.5f + n * 1.8f, c[to]); g.strokePath(q, juce::PathStrokeType(t));
    }
    for (int i = 0; i < 4; ++i) { const auto k = static_cast<std::size_t>(i); g.setColour(theme::black); g.fillEllipse(juce::Rectangle<float>(30, 30).withCentre(c[k])); g.setColour(theme::pineLight); g.drawEllipse(juce::Rectangle<float>(30, 30).withCentre(c[k]), 1.2f); theme::label(g, names[i], juce::Rectangle<float>(30, 30).withCentre(c[k]), 13, theme::text, juce::Justification::centred, true); }
    theme::label(g, "LEFT", r.reduced(6, 3).withHeight(12), 10, theme::dim, juce::Justification::left); theme::label(g, "RIGHT", r.reduced(6, 3).removeFromBottom(12), 10, theme::dim, juce::Justification::left);
}
void drawResponse(juce::Graphics& g, juce::Rectangle<float> r, const MatrixSettings& s) {
    screen(g, r = r.reduced(3)); const auto f = r.reduced(6, 8).withTrimmedBottom(8);
    auto yOf = [&](double d) { return static_cast<float>(juce::jmap(juce::jlimit(-30.0, 18.0, d), -30.0, 18.0, static_cast<double>(f.getBottom()), static_cast<double>(f.getY()))); };
    for (auto [hz, name] : { std::pair<double, const char*> { 100, "100" }, { 1000, "1k" }, { 10000, "10k" } }) { const float x = f.getX() + f.getWidth() * static_cast<float>(std::log(hz / 30) / std::log(600.0)); g.setColour(theme::pineLight.withAlpha(0.2f)); g.drawVerticalLine(juce::roundToInt(x), f.getY(), f.getBottom()); theme::label(g, name, { x - 15, f.getBottom(), 30, 11 }, 9.5f, theme::dim); }
    g.setColour(theme::pineLight.withAlpha(0.25f)); g.drawHorizontalLine(juce::roundToInt(yOf(0)), f.getX(), f.getRight());
    juce::Path q; const int n = 220; for (int i = 0; i <= n; ++i) { const double hz = 30 * std::pow(600.0, i / static_cast<double>(n)); const float x = f.getX() + f.getWidth() * static_cast<float>(i) / n, y = yOf(20 * std::log10(PhaseMatrix::response(s, 48000, hz) + 1e-6)); if (i == 0) q.startNewSubPath(x, y); else q.lineTo(x, y); }
    g.setColour(theme::amber); g.strokePath(q, juce::PathStrokeType(1.5f)); theme::label(g, "WET RESPONSE, LEFT", r.reduced(7, 3).withHeight(12), 9.5f, theme::dim, juce::Justification::right);
}
} // namespace

MatrixPage::MatrixPage(PolarAudioProcessor& processor) : Page(processor) {
    section(0, 0, 996, 256, "SIGNAL FLOW");
    add<FlowView>({ 10, 18, 976, 172 }, p);
    add<Choice>({ 14, 200, 140, 42 }, p, P::topology, "ROUTING");
    for (int i = 0; i < kNumSlots; ++i) add<Choice>({ 170 + i * 163, 200, 155, 42 }, p, P::slot1 + i, "SLOT " + juce::String(i + 1));

    section(0, 264, 770, 382, "PHASE MATRIX");
    add<Lever>({ 14, 288, 60, 74 }, p, P::mxOn, "ON");
    add<Choice>({ 84, 292, 170, 42 }, p, P::mxConfig, "ROUTING");
    add<Choice>({ 84, 336, 80, 42 }, p, P::mxStages, "STAGES");
    add<Lever>({ 182, 336, 60, 70 }, p, P::mxInvert, "INVERT", false, theme::ice);
    auto& net = add<Canvas>({ 12, 412, 246, 224 }); net.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { drawNetwork(g, r, liveSettings(p)); };
    knobs({ { P::mxFreq, "FREQUENCY" }, { P::mxSpread, "SPREAD" }, { P::mxOffset, "LINE OFFSET" }, { P::mxStereo, "L/R OFFSET" }, { P::mxFeedback, "FEEDBACK" }, { P::mxCross, "CROSS" },
            { P::mxTwist, "TWIST" }, { P::mxTime, "TIME" }, { P::mxLowCut, "LOW CUT" }, { P::mxHighCut, "HIGH CUT" }, { P::mxMix, "MIX" } }, 262, 288, 6, 83, 98, 52);
    auto& curve = add<Canvas>({ 264, 490, 494, 146 }); curve.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { drawResponse(g, r, liveSettings(p)); };
    auto tick = std::make_shared<int>(0); curve.changed = [tick] { return ++*tick % 2 == 0; };   // 15 Hz is enough

    section(782, 264, 214, 382, "GLOBAL LOOP");
    knobs({ { P::gfAmount, "FEEDBACK" }, { P::gfTime, "TIME" }, { P::gfTone, "TONE" }, { P::gfCross, "CROSS" } }, 794, 300, 2, 95, 118, 58);
    decorate([](juce::Graphics& g) { theme::label(g, "Click a module above to switch it.", { 792, 556, 194, 16 }, 11, theme::dim); theme::label(g, "Right-click any knob to modulate it.", { 792, 574, 194, 16 }, 11, theme::dim); });
}
