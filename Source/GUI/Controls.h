#pragma once
#include "GUI/Theme.h"
#include "Plugin/PluginProcessor.h"

/** Anything that follows live values; refresh() runs at 30 Hz while its page is visible. */
struct Live { virtual ~Live() = default; virtual void refresh() = 0; };

/** Black rotary knob with engraved ticks, caption and a live modulation mark. */
class Knob : public juce::Slider, public Live {
public:
    using Marks = std::vector<std::pair<double, juce::String>>;            // 0..1 travel, legend
    Knob(PolarAudioProcessor&, int param, juce::String caption, float diameter, Marks marks = {});
    void refresh() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent& e) override { Slider::mouseEnter(e); repaint(); }
    void mouseExit(const juce::MouseEvent& e) override { Slider::mouseExit(e); repaint(); }
    void valueChanged() override { repaint(); }
private:
    void showMenu();
    PolarAudioProcessor& p_;
    int param_;
    juce::String caption_;
    float diameter_, live_ = -1.0f;
    Marks marks_;
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/** Chrome lever. Two positions: LED above, caption below. More: legends at the side. */
class Lever : public juce::Component, public juce::SettableTooltipClient {
public:
    Lever(PolarAudioProcessor&, int param, juce::String caption, bool sideLegends = false, juce::Colour ledColour = theme::mint);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter& param_;
    juce::String caption_; juce::StringArray items_;
    bool side_; juce::Colour led_; int value_ = 0;
    juce::ParameterAttachment attachment_;
};

/** Red display that opens a menu. */
class Choice : public juce::Component, public juce::SettableTooltipClient {
public:
    Choice(PolarAudioProcessor&, int param, juce::String caption);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    static juce::PopupMenu destinationMenu(int current, int firstId);
private:
    int index_;
    juce::RangedAudioParameter& param_;
    juce::String caption_; juce::StringArray items_; int value_ = 0; float wheel_ = 0;
    juce::ParameterAttachment attachment_;
};

/** Momentary or lit push button without a parameter. */
class Push : public juce::Component, public Live {
public:
    Push(juce::String text, std::function<void()> action, std::function<bool()> lit = {}, juce::Colour c = theme::mint);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { down_ = true; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override { down_ = false; repaint(); if (contains(e.getPosition()) && action_) action_(); }
    void refresh() override { const bool on = lit_ && lit_(); if (on != on_) { on_ = on; repaint(); } }
    void setText(const juce::String& t) { if (t != text_) { text_ = t; repaint(); } }
private:
    juce::String text_; std::function<void()> action_; std::function<bool()> lit_; juce::Colour colour_; bool down_ = false, on_ = false;
};

/** Horizontal bipolar bar for modulation amounts. */
class AmountBar : public juce::Slider {
public:
    AmountBar(PolarAudioProcessor&, int param);
    void paint(juce::Graphics&) override;
private:
    juce::SliderParameterAttachment attachment_;
};

class VuMeter : public juce::Component {
public:
    explicit VuMeter(juce::String name) : name_(std::move(name)) { setInterceptsMouseClicks(false, false); }
    void push(float peak);                                   // once per frame
    void paint(juce::Graphics&) override;
private:
    static float angleFor(float vu);
    juce::String name_; float level_ = 0, shown_ = -1; int clip_ = 0;
};

/** Generic live drawing area. */
class Canvas : public juce::Component, public Live {
public:
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> draw;
    std::function<bool()> changed;                           // empty = always repaint
    std::function<void(const juce::MouseEvent&)> click, drag;
    void paint(juce::Graphics& g) override { if (draw) draw(g, getLocalBounds().toFloat()); }
    void refresh() override { if (! changed || changed()) repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { if (click) click(e); }
    void mouseDrag(const juce::MouseEvent& e) override { if (drag) drag(e); }
};
