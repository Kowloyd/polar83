#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

/** Visual identity: wooden case, maritime-pine front panel, black knobs, engraved lines. */
namespace theme {
inline constexpr int kWidth = 1280, kHeight = 818, kWood = 30;
inline const juce::Colour pineTop { 0xff3f766b }, pineBottom { 0xff28544b }, pineDark { 0xff17382f }, pineLight { 0xff8cc0b2 };
inline const juce::Colour text { 0xffecf3ec }, dim { 0xffb3cdc3 }, amber { 0xffffb765 }, mint { 0xffb6ffd2 }, ice { 0xffd6ecff };
inline const juce::Colour display { 0xffa93c24 }, displayText { 0xffffcfa8 }, black { 0xff17191a };

juce::Font font(float height, bool bold = false);
juce::Font mono(float height);

juce::Image makeWood(int w, int h, bool vertical, int seed);
juce::Image makePanel(int w, int h);

void engravedLine(juce::Graphics&, const juce::Path&, float thickness = 1.4f);
/** Frame with one cut corner and a title interrupting its top edge. */
void section(juce::Graphics&, juce::Rectangle<float>, const juce::String& title);
void screw(juce::Graphics&, float x, float y, float r, float angle);
void led(juce::Graphics&, juce::Point<float>, float r, juce::Colour, bool on);
void displayGlass(juce::Graphics&, juce::Rectangle<float>);
void label(juce::Graphics&, const juce::String&, juce::Rectangle<float>, float height = 11.0f, juce::Colour = text, juce::Justification = juce::Justification::centred, bool bold = false);

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override { return font(14.0f); }
};
} // namespace theme
