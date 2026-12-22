#include "GUI/Page.h"
#include "Plugin/ParameterLayout.h"

using namespace polar;

namespace {
const juce::Colour kLaneColours[] = { juce::Colour(0xffffb765), juce::Colour(0xffa8f5c8), juce::Colour(0xff8fd0ff), juce::Colour(0xffff8f73), juce::Colour(0xfff2e27a), juce::Colour(0xffd6a8ff), juce::Colour(0xff7fe3dc), juce::Colour(0xffffa8c8) };
enum class Tool { Edit, Draw, Erase };

class TimePage : public Page {
public:
    explicit TimePage(PolarAudioProcessor& processor) : Page(processor), t_(processor.timeline()) {
        section(0, 0, 236, 646, "LANES"); section(244, 0, 752, 560, "TIMELINE"); section(244, 568, 752, 78, "TRANSPORT");
        for (int i = 0; i < Timeline::kLanes; ++i) {
            auto& row = add<Canvas>({ 8, 20 + i * 64, 220, 60 });
            row.draw = [this, i](juce::Graphics& g, juce::Rectangle<float> r) { drawLane(g, r.reduced(2), i); };
            row.changed = [] { return false; };
            row.click = [this, i](const juce::MouseEvent& e) { lane_ = i; if (e.x > 188) { sync(); lane().enabled = ! lane().enabled; commit(); } else if (e.x > 22 && e.y < 34) chooseParam(); rows(); };
            rows_.push_back(&row);
        }
        add<Push>({ 8, 540, 108, 28 }, "CLEAR LANE", [this] { sync(); const int q = lane().param; lane() = TimeLane {}; lane().param = q; if (q >= 0) { flat(); } commit(); });
        add<Push>({ 120, 540, 108, 28 }, "REMOVE", [this] { sync(); lane() = TimeLane {}; commit(); });
        decorate([](juce::Graphics& g) { int y = 578; for (const char* s : { "Click: add point.  Drag: move.", "Right-click: delete point.", "Wheel over a curve: bend it." }) { theme::label(g, s, { 10, static_cast<float>(y), 216, 16 }, 11, theme::dim); y += 17; } });

        const char* tools[] = { "EDIT", "DRAW", "ERASE" };
        for (int i = 0; i < 3; ++i) add<Push>({ 256 + 74 * i, 18, 72, 28 }, tools[i], [this, i] { tool_ = static_cast<Tool>(i); }, [this, i] { return tool_ == static_cast<Tool>(i); });
        const auto names = juce::StringArray::fromTokens(kCurveNames, "|", ""); const char* shortNames[] = { "LINE", "BEZIER", "EXP", "LOG", "STEP", "RANDOM", "SMOOTH" };
        for (int i = 0; i < static_cast<int>(Curve::count); ++i) add<Push>({ 490 + 71 * i, 18, 70, 28 }, shortNames[i], [this, i] { setCurve(static_cast<Curve>(i)); }, [this, i] { return curve_ == static_cast<Curve>(i); }, theme::amber).setTitle(names[i]);
        addAndMakeVisible(view_); view_.setBounds(254, 52, 732, 498);

        add<Lever>({ 254, 571, 56, 74 }, p, P::tdOn, "ON");
        add<Push>({ 316, 594, 78, 32 }, "START", [this] { if (! isOn(P::tdOn)) p.setPlain(P::tdOn, 1); p.trigger(); }, [this] { return p.engine.telemetry.timeRunning.load(); });
        add<Push>({ 396, 594, 66, 32 }, "STOP", [this] { p.stopTimeline(); });
        knob(P::tdLength, "LENGTH", 502, 574, 38, 70);
        add<Choice>({ 546, 588, 150, 42 }, p, P::tdMode, "MODE"); add<Choice>({ 700, 588, 140, 42 }, p, P::tdSync, "CLOCK"); add<Choice>({ 844, 588, 140, 42 }, p, P::tdTrig, "TRIGGER");
        for (int i = 0; i < Timeline::kLanes; ++i) if (t_.lane[static_cast<std::size_t>(i)].param >= 0) { lane_ = i; break; }
    }
    void refresh() override {
        Page::refresh();
        if (! dragging_ && ! same(p.timeline())) { t_ = p.timeline(); rows(); view_.repaint(); }
        const float pos = p.engine.telemetry.timePos.load(), len = p.plain(P::tdLength); const bool run = p.engine.telemetry.timeRunning.load();
        if (pos != pos_ || run != run_ || len != len_) { pos_ = pos; run_ = run; len_ = len; view_.repaint(); }
    }
private:
    struct View : juce::Component {
        explicit View(TimePage& o) : o_(o) {}
        void paint(juce::Graphics& g) override { o_.drawTimeline(g, area()); }
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(4).withTrimmedBottom(16).withTrimmedLeft(4); }
        void mouseDown(const juce::MouseEvent& e) override { o_.down(e.position, e.mods.isPopupMenu()); }
        void mouseDrag(const juce::MouseEvent& e) override { o_.dragTo(e.position); }
        void mouseUp(const juce::MouseEvent&) override { o_.up(); }
        void mouseMove(const juce::MouseEvent& e) override { o_.hover_ = e.position; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { o_.hover_ = { -1, -1 }; repaint(); }
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { o_.bend(e.position, w.deltaY); }
        TimePage& o_;
    };
    TimeLane& lane() { return t_.lane[static_cast<std::size_t>(lane_)]; }
    static TimePoint& at(TimeLane& l, int i) { return l.point[static_cast<std::size_t>(i)]; }
    bool same(const Timeline& o) const {
        for (std::size_t i = 0; i < t_.lane.size(); ++i) { const auto& a = t_.lane[i]; const auto& b = o.lane[i]; if (a.param != b.param || a.count != b.count || a.enabled != b.enabled) return false;
            for (std::size_t k = 0; k < static_cast<std::size_t>(a.count); ++k) if (a.point[k].t != b.point[k].t || a.point[k].v != b.point[k].v || a.point[k].curve != b.point[k].curve || a.point[k].bend != b.point[k].bend) return false; }
        return true;
    }
    void sync() { t_ = p.timeline(); }
    void commit() { p.setTimeline(t_); rows(); view_.repaint(); }
    void rows() { for (auto* r : rows_) r->repaint(); view_.repaint(); }
    void flat() { const float v = p.parameter(lane().param)->getValue(); lane().insert({ 0, v, curve_ }); lane().insert({ 1, v, curve_ }); }
    void chooseParam() {
        const int now = lane().param >= 0 ? kDests.fromParam[static_cast<std::size_t>(lane().param)] : 0;
        Choice::destinationMenu(now, 1).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(rows_[static_cast<std::size_t>(lane_)]), [safe = juce::Component::SafePointer<TimePage>(this), k = lane_](int id) {
            if (safe == nullptr || id == 0) return;
            auto& me = *safe; me.sync(); auto& l = me.t_.lane[static_cast<std::size_t>(k)]; me.lane_ = k;
            if (id == 1) l = TimeLane {}; else { l.param = kDests.toParam[static_cast<std::size_t>(id - 1)]; if (l.count == 0) me.flat(); } me.commit(); });
    }
    void setCurve(Curve c) { curve_ = c; if (selected_ >= 0 && selected_ < lane().count) { sync(); at(lane(), selected_).curve = c; commit(); } }

    void drawLane(juce::Graphics& g, juce::Rectangle<float> r, int i) {
        const auto& l = t_.lane[static_cast<std::size_t>(i)]; const auto c = kLaneColours[i];
        g.setColour(i == lane_ ? juce::Colour(0xff1b423a) : juce::Colour(0xff214b42)); g.fillRoundedRectangle(r, 4); g.setColour(i == lane_ ? c : theme::pineDark); g.drawRoundedRectangle(r.reduced(0.5f), 4, i == lane_ ? 1.5f : 1);
        g.setColour(c); g.fillRoundedRectangle(r.getX() + 6, r.getY() + 8, 9, r.getHeight() - 16, 2);
        theme::label(g, l.param >= 0 ? destinationName(kDests.fromParam[static_cast<std::size_t>(l.param)]) : juce::String("Choose parameter..."), { r.getX() + 22, r.getY() + 3, 160, 20 }, 12, l.param >= 0 ? theme::text : theme::dim, juce::Justification::left);
        theme::led(g, { r.getRight() - 14, r.getY() + 14 }, 3.4f, c, l.active());
        if (l.count > 0) { juce::Path q; const auto f = r.withTrimmedLeft(24).withTrimmedRight(30).withTrimmedTop(26).withTrimmedBottom(6); for (int k = 0; k <= 80; ++k) { const float t = static_cast<float>(k) / 80; const juce::Point<float> z(f.getX() + t * f.getWidth(), f.getBottom() - static_cast<float>(l.evaluate(t, 1)) * f.getHeight()); if (k == 0) q.startNewSubPath(z); else q.lineTo(z); } g.setColour(c.withAlpha(l.enabled ? 0.9f : 0.3f)); g.strokePath(q, juce::PathStrokeType(1.3f)); }
    }
    juce::Point<float> toView(const TimePoint& q) const { const auto f = view_.area(); return { f.getX() + q.t * f.getWidth(), f.getBottom() - q.v * f.getHeight() }; }
    TimePoint fromView(juce::Point<float> z) const { const auto f = view_.area(); return { juce::jlimit(0.0f, 1.0f, (z.x - f.getX()) / f.getWidth()), juce::jlimit(0.0f, 1.0f, (f.getBottom() - z.y) / f.getHeight()), curve_, 0 }; }

    void drawTimeline(juce::Graphics& g, juce::Rectangle<float> f) {
        g.setColour(theme::pineDark); g.fillRoundedRectangle(view_.getLocalBounds().toFloat(), 4); g.setColour(juce::Colour(0xff0f211c)); g.fillRoundedRectangle(view_.getLocalBounds().toFloat().reduced(1.5f), 3);
        const float len = p.plain(P::tdLength); float step = 0.1f; for (float s : { 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 15.0f }) if (len / s <= 13) { step = s; break; }
        for (int k = 0; static_cast<float>(k) * step <= len * 1.0001f; ++k) { const float x = f.getX() + f.getWidth() * static_cast<float>(k) * step / len; g.setColour(theme::pineLight.withAlpha(0.16f)); g.drawVerticalLine(juce::roundToInt(x), f.getY(), f.getBottom()); theme::label(g, juce::String(static_cast<float>(k) * step, step < 1 ? 2 : 0) + " s", juce::Rectangle<float>(44, 13).withCentre({ juce::jlimit(f.getX() + 12, f.getRight() - 16, x), f.getBottom() + 9 }), 10, theme::dim); }
        for (int k = 0; k <= 4; ++k) { g.setColour(theme::pineLight.withAlpha(k == 2 ? 0.2f : 0.1f)); g.drawHorizontalLine(juce::roundToInt(f.getY() + f.getHeight() * static_cast<float>(k) / 4), f.getX(), f.getRight()); }
        for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < Timeline::kLanes; ++i) {
            if ((i == lane_) != (pass == 1)) continue;
            const auto& l = t_.lane[static_cast<std::size_t>(i)]; if (l.count == 0 || l.param < 0) continue;
            juce::Path q; const int n = pass ? 720 : 240; for (int k = 0; k <= n; ++k) { const float t = static_cast<float>(k) / static_cast<float>(n); const juce::Point<float> z(f.getX() + t * f.getWidth(), f.getBottom() - static_cast<float>(l.evaluate(t, p.engine.telemetry.timeRunning.load() ? 2u : 1u)) * f.getHeight()); if (k == 0) q.startNewSubPath(z); else q.lineTo(z); }
            const auto c = kLaneColours[i].withAlpha(pass ? (l.enabled ? 1.0f : 0.4f) : 0.32f);
            if (pass) { auto fill = q; fill.lineTo(f.getBottomRight()); fill.lineTo(f.getBottomLeft()); fill.closeSubPath(); g.setColour(c.withAlpha(0.09f)); g.fillPath(fill); }
            g.setColour(c); g.strokePath(q, juce::PathStrokeType(pass ? 2.2f : 1.2f));
            if (pass && (l.count < 60 || tool_ == Tool::Erase)) for (int k = 0; k < l.count; ++k) { const auto z = toView(l.point[static_cast<std::size_t>(k)]); g.setColour(theme::black); g.fillEllipse(juce::Rectangle<float>(11, 11).withCentre(z)); g.setColour(k == selected_ ? juce::Colours::white : c); g.drawEllipse(juce::Rectangle<float>(11, 11).withCentre(z), 2); }
        }
        if (lane().param < 0) theme::label(g, "Choose a parameter for this lane on the left, then draw its curve.", f, 15, theme::dim);
        if (run_ || pos_ > 0) { const float x = f.getX() + pos_ * f.getWidth(); g.setColour(theme::display.brighter(0.5f).withAlpha(run_ ? 1.0f : 0.5f)); g.fillRect(x - 0.8f, f.getY(), 1.6f, f.getHeight()); }
        if (lane().param >= 0 && f.contains(hover_)) { const auto h = fromView(hover_); const auto s = juce::String(h.t * len, 2) + " s   " + formatValue(lane().param, toPlain(paramInfo(lane().param), h.v)); const auto b = juce::Rectangle<float>(150, 18).withPosition(juce::jmin(hover_.x + 12, f.getRight() - 150), juce::jmax(f.getY(), hover_.y - 24)); g.setColour(theme::black.withAlpha(0.85f)); g.fillRoundedRectangle(b, 3); theme::label(g, s, b, 11, theme::amber); }
    }
    int hit(juce::Point<float> z) { int best = -1; float d = 11; for (int k = 0; k < lane().count; ++k) { const float q = toView(at(lane(), k)).getDistanceFrom(z); if (q < d) { d = q; best = k; } } return best; }
    void down(juce::Point<float> z, bool remove) {
        sync(); selected_ = -1; if (lane().param < 0) { rows(); return; }
        const int k = hit(z);
        if (remove || tool_ == Tool::Erase) { if (k >= 0) lane().erase(k); eraseMode_ = true; dragging_ = true; view_.repaint(); return; }
        dragging_ = true; eraseMode_ = false;
        if (tool_ == Tool::Draw) { last_ = fromView(z); lane().insert(last_); view_.repaint(); return; }
        if (k < 0) { const auto q = fromView(z); if (lane().insert(q)) for (int i = 0; i < lane().count; ++i) if (at(lane(), i).t == q.t && at(lane(), i).v == q.v) selected_ = i; } else { selected_ = k; curve_ = at(lane(), k).curve; }
        view_.repaint();
    }
    void dragTo(juce::Point<float> z) {
        if (! dragging_) return;
        hover_ = z; auto& l = lane();
        if (eraseMode_) { const int k = hit(z); if (k >= 0) l.erase(k); }
        else if (tool_ == Tool::Draw) {
            const auto q = fromView(z); const float a = juce::jmin(last_.t, q.t), b = juce::jmax(last_.t, q.t); if (b - a < 1.0f / 220.0f) return;
            for (int k = l.count - 1; k >= 0; --k) if (at(l, k).t >= a && at(l, k).t <= b && at(l, k).t != last_.t) l.erase(k);   // the stroke replaces what it covers
            auto n = q; n.curve = Curve::Linear; l.insert(n); last_ = n;
        } else if (selected_ >= 0) {
            auto q = fromView(z); auto& s = at(l, selected_); const float lo = selected_ > 0 ? at(l, selected_ - 1).t : 0.0f, hi = selected_ + 1 < l.count ? at(l, selected_ + 1).t : 1.0f; s.t = juce::jlimit(lo, hi, q.t); s.v = q.v;
        }
        view_.repaint();
    }
    void up() { if (dragging_) { dragging_ = false; commit(); } }
    void bend(juce::Point<float> z, float amount) { sync(); const float t = fromView(z).t; for (int k = 0; k + 1 < lane().count; ++k) if (at(lane(), k).t <= t && at(lane(), k + 1).t > t) { auto& q = at(lane(), k); if (q.curve == Curve::Linear) q.curve = Curve::Bezier; q.bend = juce::jlimit(-1.0f, 1.0f, q.bend + amount); commit(); return; } }

    Timeline t_; View view_ { *this }; std::vector<Canvas*> rows_;
    int lane_ = 0, selected_ = -1; Tool tool_ = Tool::Edit; Curve curve_ = Curve::Linear; TimePoint last_;
    bool dragging_ = false, eraseMode_ = false, run_ = false; float pos_ = 0, len_ = 0; juce::Point<float> hover_ { -1, -1 };
};
} // namespace

std::unique_ptr<Page> makeTimeDesignerPage(PolarAudioProcessor& p) { return std::make_unique<TimePage>(p); }
