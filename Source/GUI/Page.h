#pragma once
#include "GUI/Controls.h"

/** One interface page: a cached engraved background plus controls. */
class Page : public juce::Component {
public:
    explicit Page(PolarAudioProcessor&);
    virtual void refresh();                                  // 30 Hz, only while visible
    void resized() override { backdrop_.setBounds(getLocalBounds()); }

protected:
    using Paint = std::function<void(juce::Graphics&)>;
    void decorate(Paint item) { backdrop_.items.push_back(std::move(item)); }
    void section(int x, int y, int w, int h, const juce::String& title);
    Knob& knob(int param, const juce::String& caption, int centreX, int y, float diameter = 44, int width = 74, Knob::Marks marks = {});
    /** Row of evenly spaced knobs. */
    void knobs(std::initializer_list<std::pair<int, const char*>> list, int x, int y, int columns, int cellW, int cellH, float diameter = 44);
    template <typename T, typename... Args> T& add(juce::Rectangle<int> bounds, Args&&... args) {
        auto c = std::make_unique<T>(std::forward<Args>(args)...);
        auto& ref = *c;
        ref.setBounds(bounds); addAndMakeVisible(ref);
        if (auto* l = dynamic_cast<Live*>(&ref)) live_.push_back(l);
        owned_.push_back(std::move(c));
        return ref;
    }
    bool isOn(int param) const { return p.plain(param) >= 0.5f; }
    PolarAudioProcessor& p;

private:
    struct Backdrop : juce::Component { std::vector<Paint> items; void paint(juce::Graphics& g) override { for (auto& i : items) i(g); } } backdrop_;
    std::vector<std::unique_ptr<juce::Component>> owned_;
    std::vector<Live*> live_;
};

struct VintagePage : Page { explicit VintagePage(PolarAudioProcessor&); };
struct MatrixPage : Page { explicit MatrixPage(PolarAudioProcessor&); };
struct MotionPage : Page { explicit MotionPage(PolarAudioProcessor&); };
struct ExperimentalPage : Page { explicit ExperimentalPage(PolarAudioProcessor&); };
std::unique_ptr<Page> makeTimeDesignerPage(PolarAudioProcessor&);
std::unique_ptr<Page> makePresetPage(PolarAudioProcessor&);
