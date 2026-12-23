#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/PolarEngine.h"
#include "Presets/PresetManager.h"

/** JUCE shell around polar::PolarEngine: parameters, state, host transport, MIDI, buses. */
class PolarAudioProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    PolarAudioProcessor();
    ~PolarAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { render(b, m); }
    void processBlock(juce::AudioBuffer<double>& b, juce::MidiBuffer& m) override { render(b, m); }
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "POLAR 83"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return parameter(polar::P::bypass); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program_; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- Message-thread interface for the editor and the preset manager
    juce::RangedAudioParameter* parameter(int i) const noexcept { return params_[static_cast<std::size_t>(i)]; }
    float plain(int i) const { return parameter(i)->convertFrom0to1(parameter(i)->getValue()); }
    void setPlain(int i, double value);                       // with host notification
    juce::ValueTree saveState();
    bool loadState(const juce::ValueTree&);
    void loadFactory(int index);

    const polar::Timeline& timeline() const noexcept { return *timeline_; }
    void setTimeline(const polar::Timeline&);
    void trigger() noexcept { trigger_.store(true); }
    void stopTimeline() noexcept { stop_.store(true); }

    void startRecording();
    void stopRecording();
    void clearRecording();
    bool isRecording() const noexcept { return capture_.active(); }
    const polar::MotionData& motion() const noexcept { return *motion_; }
    int recordedSamples() const noexcept { return capture_.data().length; }

    /** Runs 50 times per second on the message thread: recording, latency, freeze captures. */
    void housekeeping();

    /** Writes the momentary, modulated values into the panel ("keep this state"). */
    void captureEvolution();

    juce::AudioProcessorValueTreeState apvts;
    polar::PolarEngine engine;
    PresetManager presets { *this };

private:
    template <typename Sample> void render(juce::AudioBuffer<Sample>&, juce::MidiBuffer&);
    void timerCallback() override { housekeeping(); }
    std::array<float, polar::kNumParams> snapshot() const;

    std::array<juce::RangedAudioParameter*, polar::kNumParams> params_ {};
    std::vector<double> left_, right_;
    std::atomic<bool> trigger_ { false }, stop_ { false };
    juce::CriticalSection dataLock_;                          // never taken by the audio thread
    std::unique_ptr<polar::Timeline> timeline_ = std::make_unique<polar::Timeline>();
    std::unique_ptr<polar::MotionData> motion_ = std::make_unique<polar::MotionData>();
    polar::FreezeSnapshot freeze_;
    std::unique_ptr<polar::Spectrum> spectrum_ = std::make_unique<polar::Spectrum>();
    polar::MotionCapture capture_;
    int program_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PolarAudioProcessor)
};
