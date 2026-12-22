#include "GUI/PluginEditor.h"

using namespace juce; using namespace polar;

/** Static artwork: wood frame and brushed front panel. */
class PolarEditor::Case : public Component {
public:
    Case() { setBufferedToImage(true); setInterceptsMouseClicks(false, false); }
    void paint(Graphics& g) override {
        const float W = theme::kWidth, H = theme::kHeight, B = theme::kWood;
        static const Image top = theme::makeWood(2 * theme::kWidth, 2 * theme::kWood, false, 11), bottom = theme::makeWood(2 * theme::kWidth, 2 * theme::kWood, false, 23),
                           left = theme::makeWood(2 * theme::kWood, 2 * theme::kHeight, true, 37), right = theme::makeWood(2 * theme::kWood, 2 * theme::kHeight, true, 41),
                           panel = theme::makePanel(theme::kWidth - 2 * theme::kWood, theme::kHeight - 2 * theme::kWood);
        auto plank = [&](const Image& i, Rectangle<float> r, std::initializer_list<Point<float>> shape, float light) {
            Path q; bool first = true; for (auto z : shape) { if (first) q.startNewSubPath(z); else q.lineTo(z); first = false; } q.closeSubPath();
            Graphics::ScopedSaveState s(g); g.reduceClipRegion(q); g.drawImage(i, r); g.setColour((light > 0 ? Colours::white : Colours::black).withAlpha(std::abs(light))); g.fillRect(r); };
        plank(top, { 0, 0, W, B }, { { 0, 0 }, { W, 0 }, { W - B, B }, { B, B } }, 0.07f);
        plank(bottom, { 0, H - B, W, B }, { { 0, H }, { W, H }, { W - B, H - B }, { B, H - B } }, -0.16f);
        plank(left, { 0, 0, B, H }, { { 0, 0 }, { B, B }, { B, H - B }, { 0, H } }, 0.02f);
        plank(right, { W - B, 0, B, H }, { { W, 0 }, { W - B, B }, { W - B, H - B }, { W, H } }, -0.08f);
        g.setColour(Colours::black.withAlpha(0.45f)); for (auto l : { Line<float>(0, 0, B, B), { W, 0, W - B, B }, { 0, H, B, H - B }, { W, H, W - B, H - B } }) g.drawLine(l, 1.1f);
        g.setGradientFill({ Colours::white.withAlpha(0.22f), 0, 0, Colours::transparentWhite, 0, 5, false }); g.fillRect(0.0f, 0.0f, W, 5.0f);
        const Rectangle<float> f(B, B, W - 2 * B, H - 2 * B);
        g.drawImage(panel, f);
        for (int i = 0; i < 9; ++i) { g.setColour(Colours::black.withAlpha(0.055f * static_cast<float>(9 - i))); g.drawRect(f.reduced(static_cast<float>(i)), 1.0f); }   // the panel sits deeper than the wood
        g.setColour(Colours::black.withAlpha(0.8f)); g.drawRect(f.expanded(1), 1.5f);
        for (auto z : { Point<float>(B + 12, B + 12), { W - B - 12, B + 12 }, { B + 12, H - B - 12 }, { W - B - 12, H - B - 12 } }) theme::screw(g, z.x, z.y, 6, 0.5f + z.x * 0.01f + z.y * 0.003f);
    }
};

/** Header and master column; visible on every page. */
class PolarEditor::Chrome : public Page {
public:
    Chrome(PolarAudioProcessor& processor, PolarEditor& e) : Page(processor) {
        decorate([](Graphics& g) {
            theme::label(g, "POLAR 83", { 60, 38, 190, 32 }, 30, theme::text, Justification::left, true);
            theme::label(g, "EXPERIMENTAL PHASE LABORATORY", { 61, 68, 200, 14 }, 10.5f, theme::dim, Justification::left);
            Path q; q.startNewSubPath(50, 122); q.lineTo(1230, 122); theme::engravedLine(g, q); });
        const char* modes[] = { "VINTAGE", "HYBRID", "EXPERIMENTAL" };
        for (int i = 0; i < 3; ++i) add<Push>({ 278 + (i == 2 ? 200 : i * 100), 42, i == 2 ? 128 : 98, 34 }, modes[i], [this, i] { p.setPlain(P::mode, i); }, [this, i] { return roundToInt(p.plain(P::mode)) == i; }, theme::amber);
        add<Push>({ 640, 42, 34, 34 }, "<", [this] { p.presets.step(-1); }); add<Push>({ 936, 42, 34, 34 }, ">", [this] { p.presets.step(1); });
        auto& name = add<Canvas>({ 676, 42, 258, 34 }); auto shown = std::make_shared<String>();
        name.changed = [this, shown] { const auto n = p.presets.currentName(); if (n == *shown) return false; *shown = n; return true; };
        name.draw = [this](Graphics& g, Rectangle<float> r) { theme::displayGlass(g, r.reduced(3)); g.setColour(theme::displayText); g.setFont(theme::mono(16)); g.drawFittedText(p.presets.currentName().toUpperCase(), r.reduced(8, 0).toNearestInt(), Justification::centred, 1, 0.7f); };
        name.click = [&e](const MouseEvent&) { e.showPage(5); };
        const char* tabs[] = { "VINTAGE", "MATRIX", "MOTION", "EXPERIMENTAL", "TIME DESIGNER", "PRESETS" };
        for (int i = 0; i < kPages; ++i) add<Push>({ 58 + i * 152, 88, 148, 28 }, tabs[i], [&e, i] { e.showPage(i); }, [&e, i] { return e.page_ == i; }, theme::ice);
        add<Choice>({ 1070, 38, 156, 40 }, p, P::oversample, "OVERSAMPLING");

        section(1052, 128, 182, 646 - 4, "OUTPUT");
        for (int c = 0; c < 2; ++c) { vu_[static_cast<std::size_t>(c)] = std::make_unique<VuMeter>(c == 0 ? "VU  LEFT" : "VU  RIGHT"); addAndMakeVisible(*vu_[static_cast<std::size_t>(c)]); vu_[static_cast<std::size_t>(c)]->setBounds(1064, 150 + 98 * c, 158, 94); }
        const char* taps[] = { "IN", "WET", "OUT" };
        for (int i = 0; i < 3; ++i) add<Push>({ 1064 + 53 * i, 348, 52, 26 }, taps[i], [this, i] { tap_ = i; }, [this, i] { return tap_ == i; });
        auto& corr = add<Canvas>({ 1064, 376, 158, 30 });
        corr.draw = [this](Graphics& g, Rectangle<float> r) { theme::label(g, "-1       CORRELATION       +1", r.removeFromBottom(13), 9.5f, theme::dim); r = r.reduced(4, 3); g.setColour(Colour(0xff0f211c)); g.fillRoundedRectangle(r, 3); const float v = p.engine.telemetry.correlation.load(), x = jmap(jlimit(-1.0f, 1.0f, v), -1.0f, 1.0f, r.getX() + 4, r.getRight() - 4); g.setColour(theme::dim.withAlpha(0.5f)); g.fillRect(r.getCentreX() - 0.5f, r.getY(), 1.0f, r.getHeight()); g.setColour(v < 0 ? Colour(0xffff6a4d) : theme::mint); g.fillRoundedRectangle(x - 3, r.getY() + 1, 6, r.getHeight() - 2, 2); };
        knobs({ { P::inGain, "INPUT" }, { P::outGain, "OUTPUT" }, { P::mix, "DRY / WET" }, { P::width, "WIDTH" } }, 1062, 414, 2, 81, 96, 52);
        add<Choice>({ 1064, 612, 158, 40 }, p, P::safety, "OUTPUT SAFETY");
        auto& red = add<Canvas>({ 1064, 653, 158, 14 }); red.draw = [this](Graphics& g, Rectangle<float> r) { const float d = Decibels::gainToDecibels(p.engine.telemetry.reduction.load()); if (d < -0.1f) theme::label(g, "LIMITING  " + String(d, 1) + " dB", r, 10.5f, theme::amber); };
        add<Lever>({ 1076, 676, 60, 74 }, p, P::mono, "MONO", false, theme::ice);
        auto& power = add<Canvas>({ 1150, 672, 66, 80 });
        power.click = [this](const MouseEvent&) { p.setPlain(P::bypass, isOn(P::bypass) ? 0 : 1); };
        power.draw = [this](Graphics& g, Rectangle<float> r) { const Point<float> c(r.getCentreX(), 39); theme::led(g, { c.x, 9 }, 3.6f, theme::mint, ! isOn(P::bypass)); g.setColour(Colours::black.withAlpha(0.4f)); g.fillEllipse(Rectangle<float>(40, 40).withCentre(c.translated(0, 3)));
            g.setGradientFill({ Colour(0xffe2e6e3), c.x - 14, c.y - 16, Colour(0xff5e6662), c.x + 14, c.y + 17, false }); g.fillEllipse(Rectangle<float>(40, 40).withCentre(c)); g.setGradientFill({ Colour(0xff8f9793), c.x - 10, c.y - 12, Colour(0xffd5dad7), c.x + 10, c.y + 12, false }); g.fillEllipse(Rectangle<float>(29, 29).withCentre(c)); g.setColour(Colour(0xff39403d)); g.drawEllipse(Rectangle<float>(29, 29).withCentre(c), 1); theme::label(g, "POWER", r.removeFromBottom(15), 11); };
    }
    void refresh() override {
        Page::refresh(); auto& t = p.engine.telemetry;
        for (std::size_t c = 0; c < 2; ++c) { const float v[] = { Telemetry::take(t.in[c]), Telemetry::take(t.wet[c]), Telemetry::take(t.out[c]) }; vu_[c]->push(v[tap_]); }
    }
private:
    std::array<std::unique_ptr<VuMeter>, 2> vu_; int tap_ = 2;
};

PolarEditor::PolarEditor(PolarAudioProcessor& p) : AudioProcessorEditor(p), p_(p) {
    setLookAndFeel(&look_);
    addAndMakeVisible(root_); root_.setBounds(0, 0, theme::kWidth, theme::kHeight);
    case_ = std::make_unique<Case>(); root_.addAndMakeVisible(*case_); case_->setBounds(root_.getLocalBounds());
    chrome_ = std::make_unique<Chrome>(p, *this); root_.addAndMakeVisible(*chrome_); chrome_->setBounds(root_.getLocalBounds());
    showPage(roundToInt(p.plain(P::mode)) == 0 ? 0 : 1);
    setResizable(true, true);
    setResizeLimits(theme::kWidth / 2, theme::kHeight / 2, theme::kWidth * 3, theme::kHeight * 3);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(theme::kWidth) / theme::kHeight);
    setSize(theme::kWidth, theme::kHeight);
    startTimerHz(30);
}
PolarEditor::~PolarEditor() { stopTimer(); setLookAndFeel(nullptr); }
void PolarEditor::resized() { root_.setTransform(AffineTransform::scale(static_cast<float>(getWidth()) / theme::kWidth, static_cast<float>(getHeight()) / theme::kHeight)); }

void PolarEditor::showPage(int i) {
    if (i == page_ || ! isPositiveAndBelow(i, kPages)) return;
    auto& page = pages_[static_cast<std::size_t>(i)];
    if (page == nullptr) {                                   // built on first use
        switch (i) {
            case 0: page = std::make_unique<VintagePage>(p_); break;
            case 1: page = std::make_unique<MatrixPage>(p_); break;
            case 2: page = std::make_unique<MotionPage>(p_); break;
            case 3: page = std::make_unique<ExperimentalPage>(p_); break;
            case 4: page = makeTimeDesignerPage(p_); break;
            default: page = makePresetPage(p_);
        }
        root_.addChildComponent(*page); page->setBounds(48, 128, 996, 650);
    }
    if (page_ >= 0) pages_[static_cast<std::size_t>(page_)]->setVisible(false);
    page->setVisible(true); page_ = i; page->refresh();
}
void PolarEditor::refresh() { chrome_->refresh(); if (page_ >= 0) pages_[static_cast<std::size_t>(page_)]->refresh(); }
