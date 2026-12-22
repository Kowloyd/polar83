#include "GUI/Page.h"

Page::Page(PolarAudioProcessor& processor) : p(processor) {
    addAndMakeVisible(backdrop_);
    backdrop_.setInterceptsMouseClicks(false, false);
    backdrop_.setBufferedToImage(true);
}
void Page::refresh() { for (auto* l : live_) l->refresh(); }
void Page::section(int x, int y, int w, int h, const juce::String& title) {
    decorate([r = juce::Rectangle<int>(x, y, w, h).toFloat(), title](juce::Graphics& g) { theme::section(g, r, title); });
}
Knob& Page::knob(int param, const juce::String& caption, int cx, int y, float d, int width, Knob::Marks marks) {
    const int h = juce::roundToInt(d * 1.32f) + 18 + (marks.empty() ? 0 : 32);
    return add<Knob>({ cx - width / 2, y, width, h }, p, param, caption, d, std::move(marks));
}
void Page::knobs(std::initializer_list<std::pair<int, const char*>> list, int x, int y, int columns, int cw, int ch, float d) {
    int i = 0;
    for (const auto& [param, caption] : list) { knob(param, caption, x + cw * (i % columns) + cw / 2, y + ch * (i / columns), d, cw); ++i; }
}
