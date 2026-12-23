#include "Plugin/PluginProcessor.h"
#include "GUI/PluginEditor.h"
#include "Plugin/ParameterLayout.h"
#include "Presets/FactoryPresets.h"
#include "Presets/PresetState.h"

using namespace polar;

PolarAudioProcessor::PolarAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "POLAR83", createParameterLayout())
{
    for (int i = 0; i < kNumParams; ++i) params_[static_cast<std::size_t>(i)] = apvts.getParameter(table::kRaw[i].id);
    setLatencySamples(PolarEngine::latencyFor(juce::roundToInt(plain(P::oversample))));
    startTimerHz(MotionData::kRate);
}
PolarAudioProcessor::~PolarAudioProcessor() { stopTimer(); }

std::array<float, kNumParams> PolarAudioProcessor::snapshot() const {
    std::array<float, kNumParams> a;
    for (std::size_t i = 0; i < a.size(); ++i) a[i] = params_[i]->getValue();
    return a;
}

void PolarAudioProcessor::housekeeping() {
    const int latency = PolarEngine::latencyFor(juce::roundToInt(plain(P::oversample)));
    if (latency != getLatencySamples()) setLatencySamples(latency);
    if (engine.freezeOut.update()) { const juce::ScopedLock sl(dataLock_); freeze_ = engine.freezeOut.get(); }
    if (engine.spectrumOut.update()) { const juce::ScopedLock sl(dataLock_); *spectrum_ = engine.spectrumOut.get(); }
    if (capture_.active() && ! capture_.push(snapshot())) stopRecording();      // stops by itself after 60 s
}

void PolarAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const auto size = static_cast<std::size_t>(juce::jmax(64, samplesPerBlock));
    left_.assign(size, 0.0); right_.assign(size, 0.0);
    for (int i = 0; i < kNumParams; ++i) engine.setParam(i, parameter(i)->getValue());
    engine.prepare(sampleRate);
    setLatencySamples(engine.latency());
}

bool PolarAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return (in == mono || in == stereo) && (out == stereo || (out == mono && in == mono));
}

template <typename Sample>
void PolarAudioProcessor::render(juce::AudioBuffer<Sample>& buffer, juce::MidiBuffer& midi) {
    const juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), outs = getTotalNumOutputChannels(), ins = getTotalNumInputChannels();
    if (left_.empty() || buffer.getNumChannels() < 1) { midi.clear(); return; }

    for (int i = 0; i < kNumParams; ++i) engine.setParam(i, parameter(i)->getValue());
    HostInfo host;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition()) {
            if (const auto bpm = pos->getBpm(); bpm && *bpm > 0.0) host.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) { host.beats = *ppq; host.hasPosition = true; }
            host.playing = pos->getIsPlaying();
        }
    engine.setHost(host);
    if (trigger_.exchange(false)) engine.trigger(PolarEngine::Trigger::Button);
    if (stop_.exchange(false)) engine.stopTimeline();

    auto* a = buffer.getWritePointer(0);
    auto* b = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    auto run = [&](int from, int to) {
        while (from < to) {
            const int n = juce::jmin(static_cast<int>(left_.size()), to - from);
            for (int i = 0; i < n; ++i) {
                left_[static_cast<std::size_t>(i)] = static_cast<double>(a[from + i]);
                right_[static_cast<std::size_t>(i)] = static_cast<double>(ins > 1 && b != nullptr ? b[from + i] : a[from + i]);
            }
            engine.process(left_.data(), right_.data(), left_.data(), right_.data(), n);
            for (int i = 0; i < n; ++i) {
                const double l = left_[static_cast<std::size_t>(i)], r = right_[static_cast<std::size_t>(i)];
                if (outs > 1 && b != nullptr) { a[from + i] = static_cast<Sample>(l); b[from + i] = static_cast<Sample>(r); }
                else a[from + i] = static_cast<Sample>(0.5 * (l + r));
            }
            from += n;
        }
    };
    int position = 0;
    for (const auto meta : midi) {                                  // notes act at their exact sample
        const auto m = meta.getMessage();
        const bool wheel = m.isController() && m.getControllerNumber() == 1;
        if (! m.isNoteOn() && ! wheel) continue;
        const int at = juce::jlimit(position, total, meta.samplePosition);
        run(position, at); position = at;
        if (wheel) engine.setModWheel(m.getControllerValue() / 127.0); else engine.trigger(PolarEngine::Trigger::Midi);
    }
    run(position, total);
    for (int c = juce::jmax(outs, 1); c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, total);
    midi.clear();
}

void PolarAudioProcessor::setPlain(int i, double value) {
    auto* p = parameter(i);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
    p->endChangeGesture();
}

void PolarAudioProcessor::setTimeline(const Timeline& t) { const juce::ScopedLock sl(dataLock_); *timeline_ = t; engine.timeline.publish(t); }

void PolarAudioProcessor::startRecording() { setPlain(P::mrPlay, 0); capture_.begin(snapshot()); }
void PolarAudioProcessor::stopRecording() {
    if (! capture_.active()) return;
    const juce::ScopedLock sl(dataLock_);
    *motion_ = capture_.end();
    engine.motion.publish(*motion_);
}
void PolarAudioProcessor::clearRecording() { capture_.end(); const juce::ScopedLock sl(dataLock_); *motion_ = MotionData {}; engine.motion.publish(*motion_); }

void PolarAudioProcessor::captureEvolution() {
    std::vector<std::pair<int, float>> now;
    for (const auto& t : PhaseEvolution::targets()) now.push_back({ t.param, engine.telemetry.effective[static_cast<std::size_t>(t.param)].load() });
    const int config = juce::roundToInt(engine.telemetry.matrixConfig.load());
    setPlain(P::evOn, 0);
    for (const auto& [i, v] : now) { parameter(i)->beginChangeGesture(); parameter(i)->setValueNotifyingHost(v); parameter(i)->endChangeGesture(); }
    setPlain(P::mxConfig, config);
}

juce::ValueTree PolarAudioProcessor::saveState() {
    auto state = apvts.copyState();
    const juce::ScopedLock sl(dataLock_);
    // A freeze is only meaningful while it holds; otherwise Hold must capture afresh.
    FreezeSnapshot f = freeze_; f.valid = f.valid && plain(P::fzHold) >= 0.5f;
    writePresetData(state, *timeline_, *motion_, f, plain(P::sfHold) >= 0.5f ? *spectrum_ : Spectrum {}, *this);
    return state;
}

bool PolarAudioProcessor::loadState(const juce::ValueTree& state) {
    if (! state.hasType(apvts.state.getType())) return false;
    FreezeSnapshot f;
    {
        const juce::ScopedLock sl(dataLock_);
        readPresetData(state, *timeline_, *motion_, f, *spectrum_);
        freeze_ = f;
        engine.timeline.publish(*timeline_);
        engine.motion.publish(*motion_);
        if (spectrum_->valid) engine.spectrumIn.publish(*spectrum_);
        if (f.valid) engine.freezeIn.publish(f);                    // before Hold is switched on below
    }
    apvts.replaceState(state.createCopy());
    restoreDestinations(state, *this);
    return true;
}

void PolarAudioProcessor::loadFactory(int index) {
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow(index, static_cast<int>(all.size()))) return;
    const auto& p = all[static_cast<std::size_t>(index)];
    setTimeline(presetTimeline(p));
    clearRecording();
    if (plain(P::fzHold) >= 0.5f) setPlain(P::fzHold, 0);
    applyPreset(p, [this](int i, double v) { if (std::abs(plain(i) - v) > 1.0e-6) setPlain(i, v); });
    program_ = index;
}

int PolarAudioProcessor::getNumPrograms() { return static_cast<int>(factoryPresets().size()); }
const juce::String PolarAudioProcessor::getProgramName(int i) { return juce::isPositiveAndBelow(i, getNumPrograms()) ? factoryPresets()[static_cast<std::size_t>(i)].name : ""; }
void PolarAudioProcessor::setCurrentProgram(int i) { if (i != program_) presets.loadFactory(i); }

void PolarAudioProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = saveState();
    state.setProperty("presetName", presets.currentName(), nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}
void PolarAudioProcessor::setStateInformation(const void* data, int size) {
    if (const auto xml = getXmlFromBinary(data, size)) {
        const auto state = juce::ValueTree::fromXml(*xml);
        if (loadState(state)) presets.setCurrentName(state.getProperty("presetName", "Session").toString());
    }
}

juce::AudioProcessorEditor* PolarAudioProcessor::createEditor() { return new PolarEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PolarAudioProcessor(); }
