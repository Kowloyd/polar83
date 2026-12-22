#pragma once
#include "GUI/Page.h"

/** Wooden case, header with mode and pages, master column. Scales as one piece. */
class PolarEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PolarEditor(PolarAudioProcessor&);
    ~PolarEditor() override;
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff2a150b)); }
    void showPage(int index);
    void refresh();                                          // one animation frame
    static constexpr int kPages = 6;
private:
    void timerCallback() override { if (isShowing()) refresh(); }
    class Case; class Chrome;
    PolarAudioProcessor& p_;
    theme::Look look_;
    juce::Component root_;
    std::unique_ptr<Case> case_;
    std::unique_ptr<Chrome> chrome_;
    std::array<std::unique_ptr<Page>, kPages> pages_;
    int page_ = -1;
};
