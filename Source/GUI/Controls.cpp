#include "GUI/Controls.h"
#include "Plugin/ParameterLayout.h"

using namespace juce; using namespace polar;
static constexpr float kStart = MathConstants<float>::pi * 1.2f, kEnd = MathConstants<float>::pi * 2.8f;

// ---- Knob -----------------------------------------------------------------------------------
Knob::Knob(PolarAudioProcessor& p, int param, String caption, float diameter, Marks marks)
    : p_(p), param_(param), caption_(std::move(caption)), diameter_(diameter), marks_(std::move(marks))
{
    setSliderStyle(RotaryVerticalDrag);
    setTextBoxStyle(NoTextBox, true, 0, 0);
    setRotaryParameters(kStart, kEnd, true);
    setMouseDragSensitivity(180);
    setPaintingIsUnclipped(true);
    setTitle(p.parameter(param)->getName(64));
    attachment_ = std::make_unique<SliderParameterAttachment>(*p.parameter(param), *this);
    setDoubleClickReturnValue(true, paramInfo(param).def);
}

void Knob::refresh() {
    const float now = p_.engine.telemetry.effective[static_cast<std::size_t>(param_)].load(std::memory_order_relaxed);
    if (std::abs(now - live_) > 0.004f) { live_ = now; repaint(); }
}

void Knob::paint(Graphics& g) {
    const float r = diameter_ * 0.5f, w = static_cast<float>(getWidth());
    const Point<float> c(w * 0.5f, static_cast<float>(getHeight()) - 17.0f - r * 1.18f - (marks_.empty() ? 0.0f : 6.0f));
    const float norm = static_cast<float>(valueToProportionOfLength(getValue()));
    auto at = [&](float t, float radius) { return c.getPointOnCircumference(radius, kStart + t * (kEnd - kStart)); };

    // Engraved ticks
    if (marks_.empty()) {
        g.setColour(theme::text.withAlpha(0.75f));
        for (int i = 0; i <= 10; ++i) { const float t = static_cast<float>(i) / 10.0f; g.drawLine({ at(t, r * 1.16f), at(t, r * (i % 5 == 0 ? 1.34f : 1.27f)) }, i % 5 == 0 ? 1.3f : 0.9f); }
    } else for (const auto& [t, s] : marks_) {
        const auto f = static_cast<float>(t);
        g.setColour(theme::text); g.drawLine({ at(f, r * 1.12f), at(f, r * 1.22f) }, 1.4f);
        theme::label(g, s, Rectangle<float>(36, 14).withCentre(at(f, r * 1.22f + 13.0f)), 11.5f);
    }
    // Live value after modulation
    if (live_ >= 0.0f && std::abs(live_ - norm) > 0.006f) {
        Path arc; arc.addCentredArc(c.x, c.y, r * 1.1f, r * 1.1f, 0, kStart + norm * (kEnd - kStart), kStart + live_ * (kEnd - kStart), true);
        g.setColour(theme::amber); g.strokePath(arc, PathStrokeType(2.2f));
        g.fillEllipse(Rectangle<float>(4.5f, 4.5f).withCentre(at(live_, r * 1.1f)));
    }
    // Body: shadow, knurled skirt, brushed cap
    g.setGradientFill({ Colours::black.withAlpha(0.5f), c.x, c.y + r * 0.35f, Colours::transparentBlack, c.x, c.y + r * 1.5f, true });
    g.fillEllipse(Rectangle<float>(r * 2.5f, r * 2.5f).withCentre(c.translated(0, r * 0.25f)));
    g.setGradientFill({ Colour(0xff4b4f50), c.x - r * 0.6f, c.y - r, Colour(0xff0a0b0b), c.x + r * 0.5f, c.y + r, false });
    g.fillEllipse(Rectangle<float>(2 * r, 2 * r).withCentre(c));
    g.setColour(Colours::black.withAlpha(0.65f));
    const int ribs = r > 30 ? 64 : 40;
    for (int i = 0; i < ribs; ++i) { const float a = MathConstants<float>::twoPi * static_cast<float>(i) / static_cast<float>(ribs) + norm * 5.0f; g.drawLine({ c.getPointOnCircumference(r * 0.84f, a), c.getPointOnCircumference(r * 0.985f, a) }, 0.9f); }
    const float q = r * 0.78f;
    g.setGradientFill({ Colour(0xff565a5c), c.x - q * 0.7f, c.y - q * 0.8f, Colour(0xff1b1d1e), c.x + q * 0.6f, c.y + q * 0.9f, false });
    g.fillEllipse(Rectangle<float>(2 * q, 2 * q).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.07f));
    for (float k = 0.25f; k < 1.0f; k += 0.17f) g.drawEllipse(Rectangle<float>(2 * q * k, 2 * q * k).withCentre(c), 0.7f);
    g.setColour(Colours::black.withAlpha(0.7f)); g.drawEllipse(Rectangle<float>(2 * q, 2 * q).withCentre(c), 1.0f);
    g.setColour(Colours::white); g.drawLine({ at(norm, r * 0.34f), at(norm, r * 0.88f) }, jmax(1.8f, r * 0.075f));

    const bool active = isMouseOverOrDragging();
    theme::label(g, active ? getTextFromValue(getValue()) : caption_, { 0, static_cast<float>(getHeight()) - 15.0f, w, 14.0f }, diameter_ > 60 ? 13.0f : 11.0f, active ? theme::amber : theme::text);
}

void Knob::mouseDown(const MouseEvent& e) { if (e.mods.isPopupMenu()) showMenu(); else Slider::mouseDown(e); }

void Knob::showMenu() {
    PopupMenu m, mod;
    m.addSectionHeader(caption_ + "  " + getTextFromValue(getValue()));
    m.addItem(1, "Reset to default");
    const int dest = kDests.fromParam[static_cast<std::size_t>(param_)];
    if (dest > 0) {
        const auto sources = StringArray::fromTokens(kSourceNames, "|", "");
        for (int s = 1; s < sources.size(); ++s) mod.addItem(100 + s, sources[s]);
        m.addSubMenu("Modulate with", mod);
        for (int r = 0; r < kNumRoutes; ++r)
            if (roundToInt(p_.plain(P::m1Dst + 3 * r)) == dest && roundToInt(p_.plain(P::m1Src + 3 * r)) > 0)
                m.addItem(200 + r, "Remove " + sources[roundToInt(p_.plain(P::m1Src + 3 * r))] + " (" + String(roundToInt(100 * p_.plain(P::m1Amt + 3 * r))) + " %)");
    }
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [safe = SafePointer<Knob>(this), dest](int id) {
        if (safe == nullptr || id == 0) return;
        auto& p = safe->p_;
        if (id == 1) p.setPlain(safe->param_, paramInfo(safe->param_).def);
        else if (id >= 200) { p.setPlain(P::m1Src + 3 * (id - 200), 0); p.setPlain(P::m1Dst + 3 * (id - 200), 0); }
        else for (int r = 0; r < kNumRoutes; ++r)                          // first free route
            if (roundToInt(p.plain(P::m1Dst + 3 * r)) == 0 || roundToInt(p.plain(P::m1Src + 3 * r)) == 0) {
                p.setPlain(P::m1Amt + 3 * r, 0.25); p.setPlain(P::m1Dst + 3 * r, dest); p.setPlain(P::m1Src + 3 * r, id - 100); break;
            }
    });
}

// ---- Lever ----------------------------------------------------------------------------------
Lever::Lever(PolarAudioProcessor& p, int param, String caption, bool side, Colour c)
    : param_(*p.parameter(param)), caption_(std::move(caption)), items_(choicesOf(param)), side_(side), led_(c),
      attachment_(param_, [this](float v) { value_ = roundToInt(v); repaint(); })
{ setTitle(param_.getName(64)); attachment_.sendInitialUpdate(); }

void Lever::mouseDown(const MouseEvent& e) {
    const int n = items_.size();
    int next = (value_ + 1) % n;
    if (side_) next = jlimit(0, n - 1, static_cast<int>(static_cast<float>(e.y - 16) * static_cast<float>(n) / static_cast<float>(getHeight() - 16)));
    attachment_.setValueAsCompleteGesture(static_cast<float>(next));
}

static void drawBat(Graphics& g, Point<float> c, float up /* 1 = up, -1 = down */) {
    Path hex; hex.addPolygon(c, 6, 13.0f, 0.0f);
    g.setColour(Colours::black.withAlpha(0.35f)); g.fillPath(hex, AffineTransform::translation(0, 2.5f));
    g.setGradientFill({ Colour(0xffdfe2df), c.x - 9, c.y - 10, Colour(0xff767d79), c.x + 9, c.y + 11, false }); g.fillPath(hex);
    g.setColour(Colour(0xff454b48)); g.strokePath(hex, PathStrokeType(0.8f));
    g.setColour(Colour(0xff202523)); g.fillEllipse(Rectangle<float>(14, 14).withCentre(c));
    const Point<float> tip = c.translated(0, -15.0f * up);
    Path bat; bat.addLineSegment({ c, tip }, 6.5f); bat.addEllipse(Rectangle<float>(11, 11).withCentre(tip)); bat.addEllipse(Rectangle<float>(6.5f, 6.5f).withCentre(c));
    g.setColour(Colours::black.withAlpha(0.3f)); g.fillPath(bat, AffineTransform::translation(2, 3));
    g.setGradientFill({ Colour(0xfff6f8f6), c.x - 4, tip.y, Colour(0xff7d8581), c.x + 5, tip.y, false }); g.fillPath(bat);
}

void Lever::paint(Graphics& g) {
    const float w = static_cast<float>(getWidth()), h = static_cast<float>(getHeight());
    const int n = items_.size();
    if (side_) {
        theme::label(g, caption_, { 0, 0, w, 14 }, 11.0f, theme::text, Justification::centredLeft, true);
        const float top = 16.0f, step = (h - top) / static_cast<float>(n);
        for (int i = 0; i < n; ++i) theme::label(g, items_[i].toUpperCase(), { 40, top + step * static_cast<float>(i), w - 40, step }, 11.0f, i == value_ ? theme::amber : theme::dim, Justification::centredLeft, i == value_);
        drawBat(g, { 18, top + (h - top) * 0.5f }, n > 1 ? 1.0f - 2.0f * static_cast<float>(value_) / static_cast<float>(n - 1) : 0.0f);
        return;
    }
    theme::led(g, { w * 0.5f, 7 }, 3.6f, led_, value_ > 0);
    drawBat(g, { w * 0.5f, 38 }, value_ > 0 ? 1.0f : -1.0f);
    theme::label(g, caption_, { 0, h - 15, w, 14 }, 11.0f);
}

// ---- Choice ---------------------------------------------------------------------------------
Choice::Choice(PolarAudioProcessor& p, int param, String caption)
    : index_(param), param_(*p.parameter(param)), caption_(std::move(caption)), items_(choicesOf(param)),
      attachment_(param_, [this](float v) { value_ = roundToInt(v) - (paramInfo(index_).kind == Kind::Int ? static_cast<int>(paramInfo(index_).min) : 0); repaint(); })
{ setTitle(param_.getName(64)); attachment_.sendInitialUpdate(); }

void Choice::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(2);
    if (caption_.isNotEmpty()) theme::label(g, caption_, r.removeFromTop(14), 11.0f);
    theme::displayGlass(g, r.reduced(1));
    const auto s = items_[value_].toUpperCase();
    g.setColour(value_ == 0 && s == "NONE" ? theme::displayText.withAlpha(0.45f) : theme::displayText);
    g.setFont(theme::mono(jmin(13.0f, r.getHeight() * 0.62f)));
    g.drawFittedText(s, r.reduced(5, 0).toNearestInt(), Justification::centred, 1, 0.6f);
}

PopupMenu Choice::destinationMenu(int current, int firstId) {
    PopupMenu m; m.addItem(firstId, "None", true, current == 0);
    String last; PopupMenu sub; bool ticked = false;
    for (int d = 1; d <= kNumDests + 1; ++d) {
        const auto section = d <= kNumDests ? sectionOf(kDests.toParam[static_cast<std::size_t>(d)]) : String();
        if (section != last) { if (last.isNotEmpty()) m.addSubMenu(last, sub, true, nullptr, ticked); sub = {}; ticked = false; last = section; }
        if (d <= kNumDests) { sub.addItem(firstId + d, table::kRaw[kDests.toParam[static_cast<std::size_t>(d)]].name, true, d == current); ticked = ticked || d == current; }
    }
    return m;
}

void Choice::mouseDown(const MouseEvent&) {
    PopupMenu m;
    const bool dest = paramInfo(index_).kind == Kind::Dest;
    if (dest) m = destinationMenu(value_, 1);
    else for (int i = 0; i < items_.size(); ++i) m.addItem(i + 1, items_[i], true, i == value_);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [safe = SafePointer<Choice>(this)](int id) {
        if (safe != nullptr && id > 0) safe->attachment_.setValueAsCompleteGesture(safe->param_.convertFrom0to1(static_cast<float>(id - 1) / static_cast<float>(jmax(1, safe->items_.size() - 1))));
    });
}

void Choice::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) {
    wheel_ += w.deltaY; if (std::abs(wheel_) < 0.12f) return;
    const int next = jlimit(0, items_.size() - 1, value_ + (wheel_ > 0 ? -1 : 1)); wheel_ = 0;
    if (next != value_) attachment_.setValueAsCompleteGesture(param_.convertFrom0to1(static_cast<float>(next) / static_cast<float>(jmax(1, items_.size() - 1))));
}

// ---- Push -----------------------------------------------------------------------------------
Push::Push(String t, std::function<void()> a, std::function<bool()> lit, Colour c) : text_(std::move(t)), action_(std::move(a)), lit_(std::move(lit)), colour_(c) { setTitle(text_); }

void Push::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(2.5f);
    g.setColour(theme::pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 4.5f);
    if (down_) r.translate(0, 1);
    g.setGradientFill({ Colour(on_ ? 0xff4d5a55 : 0xff44494a), 0, r.getY(), Colour(0xff1c1e1f), 0, r.getBottom(), false }); g.fillRoundedRectangle(r, 3.5f);
    g.setColour(Colours::white.withAlpha(0.14f)); g.drawRoundedRectangle(r.reduced(0.6f), 3.5f, 0.9f);
    if (lit_) theme::led(g, { r.getX() + 11, r.getCentreY() }, 3.2f, colour_, on_);
    theme::label(g, text_, lit_ ? r.withTrimmedLeft(19).withTrimmedRight(4) : r.reduced(3, 0), 11.5f, on_ ? colour_ : theme::text, Justification::centred, true);
}

// ---- AmountBar ------------------------------------------------------------------------------
AmountBar::AmountBar(PolarAudioProcessor& p, int param) : attachment_(*p.parameter(param), *this) {
    setSliderStyle(LinearHorizontal); setTextBoxStyle(NoTextBox, true, 0, 0); setDoubleClickReturnValue(true, 0.0); setTitle(p.parameter(param)->getName(64));
}
void AmountBar::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(2, 5);
    g.setColour(theme::pineLight.withAlpha(0.3f)); g.drawRoundedRectangle(r.translated(0, 1), 3, 1);
    g.setColour(Colour(0xff10251f)); g.fillRoundedRectangle(r, 3);
    const float mid = r.getCentreX(), x = mid + static_cast<float>(getValue()) * (r.getWidth() * 0.5f - 3);
    g.setColour(getValue() >= 0 ? theme::mint.withAlpha(0.75f) : theme::amber.withAlpha(0.8f)); g.fillRect(Rectangle<float>::leftTopRightBottom(jmin(mid, x), r.getY() + 3, jmax(mid, x), r.getBottom() - 3));
    g.setColour(theme::dim); g.fillRect(mid - 0.5f, r.getY(), 1.0f, r.getHeight());
    g.setGradientFill({ Colour(0xff5a5f60), x, r.getY() - 3, Colour(0xff141616), x, r.getBottom() + 3, false }); g.fillRoundedRectangle(Rectangle<float>(9, r.getHeight() + 7).withCentre({ x, r.getCentreY() }), 2);
    g.setColour(Colours::white); g.fillRect(x - 0.6f, r.getY() - 1, 1.2f, r.getHeight() + 2);
    if (isMouseOverOrDragging()) theme::label(g, String(roundToInt(getValue() * 100)) + " %", r.withX(getValue() >= 0 ? r.getX() : mid).withWidth(r.getWidth() * 0.5f), 10.5f, theme::text);
}

// ---- VU meter -------------------------------------------------------------------------------
float VuMeter::angleFor(float vu) {                          // classic VU scale: linear in voltage
    const float t = jlimit(0.0f, 1.08f, std::pow(10.0f, vu / 20.0f) / 1.4125f);
    return jmap(t, -0.82f, 0.82f);
}
void VuMeter::push(float peak) {
    if (peak >= 0.966f) clip_ = 30; else if (clip_ > 0) --clip_;
    const float x = peak * 2.0f;                             // 0 VU = -6 dBFS peak
    level_ += (x > level_ ? 0.30f : 0.13f) * (x - level_);   // about 300 ms, as on a real movement
    const float shown = level_ + (clip_ > 0 ? 100.0f : 0.0f);
    if (std::abs(shown - shown_) > 0.002f) { shown_ = shown; repaint(); }
}
void VuMeter::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(2);
    g.setColour(Colours::black.withAlpha(0.35f)); g.fillRoundedRectangle(r.translated(0, 2), 5);
    g.setGradientFill({ Colour(0xffd3d8d4), 0, r.getY(), Colour(0xff69716d), 0, r.getBottom(), false }); g.fillRoundedRectangle(r, 5);
    auto f = r.reduced(4.5f);
    g.setGradientFill({ Colour(0xfffff4d6), f.getCentreX(), f.getY() + f.getHeight() * 0.55f, Colour(0xffd9b676), f.getX(), f.getY(), true }); g.fillRoundedRectangle(f, 2.5f);
    Graphics::ScopedSaveState s(g); g.reduceClipRegion(f.toNearestInt());
    const Point<float> pivot(f.getCentreX(), f.getBottom() + f.getHeight() * 0.42f);
    const float rad = f.getHeight() * 1.12f;
    auto arc = [&](float a, float b, Colour c, float t) { Path p; p.addCentredArc(pivot.x, pivot.y, rad, rad, 0, angleFor(a), angleFor(b), true); g.setColour(c); g.strokePath(p, PathStrokeType(t)); };
    const Colour ink(0xff2a2620), red(0xffb5301c);
    arc(-60, 0, ink, 1.1f); arc(0, 3, red, 3.0f);
    for (float v : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f }) {
        const float a = angleFor(v); g.setColour(v > 0 ? red : ink); g.drawLine({ pivot.getPointOnCircumference(rad, a), pivot.getPointOnCircumference(rad + 5, a) }, 1.1f);
        if (v == -20 || v == -10 || v == -5 || v == -3 || v == 0 || v == 3) theme::label(g, String(std::abs(roundToInt(v))), Rectangle<float>(18, 9).withCentre(pivot.getPointOnCircumference(rad + 11, a)), 9.0f, v > 0 ? red : ink);
    }
    theme::label(g, name_, f.withTrimmedTop(f.getHeight() * 0.52f).withHeight(14), 11.5f, ink, Justification::centred, true);
    theme::led(g, { f.getRight() - 10, f.getBottom() - 10 }, 3, Colour(0xffff4a30), clip_ > 0);
    const float a = angleFor(Decibels::gainToDecibels(level_, -60.0f));
    g.setColour(Colours::black.withAlpha(0.18f)); g.drawLine({ pivot.translated(2, 2), pivot.getPointOnCircumference(rad + 3, a).translated(2, 2) }, 1.6f);
    g.setColour(Colour(0xff14120f)); g.drawLine({ pivot, pivot.getPointOnCircumference(rad + 3, a) }, 1.4f);
    g.setGradientFill({ Colours::white.withAlpha(0.28f), f.getX(), f.getY(), Colours::transparentWhite, f.getX() + f.getWidth() * 0.4f, f.getBottom(), false }); g.fillRect(f);
}
