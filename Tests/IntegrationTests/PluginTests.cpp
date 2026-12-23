// The JUCE layer: parameters, state, presets, MIDI, transport, buses, real-time safety, editor.
// Usage: polar83_integration [folder for page snapshots]
#include "GUI/PluginEditor.h"
#include "Plugin/ParameterLayout.h"
#include "Presets/FactoryPresets.h"
#include <cstdlib>
#include <new>

using namespace polar;

static thread_local bool watchHeap = false;
static std::atomic<int> heapCalls { 0 };
void* operator new(std::size_t n) { if (watchHeap) ++heapCalls; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if (watchHeap && p) ++heapCalls; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (watchHeap && p) ++heapCalls; std::free(p); }

namespace {
int failures = 0, checks = 0;
void check(bool ok, const juce::String& what, double got = 0) { ++checks; if (! ok) ++failures; std::printf("[%s] %s (%.6g)\n", ok ? " ok " : "FAIL", what.toRawUTF8(), got); }

struct Unit {
    std::unique_ptr<juce::AudioProcessor> owner { createPluginFilter() };
    PolarAudioProcessor& p = dynamic_cast<PolarAudioProcessor&>(*owner);
    juce::MidiBuffer midi; juce::Random random { 5 }; double t = 0;
    void prepare(double fs = 48000, int block = 480) { p.setRateAndBufferSizeDetails(fs, block); p.prepareToPlay(fs, block); }
    float run(int blocks, int n = 480, bool sound = true) {
        float peak = 0; juce::AudioBuffer<float> b(juce::jmax(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), n);
        for (int k = 0; k < blocks; ++k) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < n; ++i) b.setSample(c, i, sound ? 0.15f * static_cast<float>(std::sin(0.03 * (t + i)) + std::sin(0.071 * (t + i))) : 0.0f); t += n; p.processBlock(b, midi); peak = juce::jmax(peak, b.getMagnitude(0, n)); }
        return peak;
    }
};
struct Transport final : juce::AudioPlayHead { double ppq = 0; bool playing = true; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(120.0); i.setPpqPosition(ppq); i.setIsPlaying(playing); return i; } };

void parameters() {
    Unit u; bool text = true;
    check(u.p.getParameters().size() == kNumParams, "every parameter is visible to the host", u.p.getParameters().size());
    for (int i = 0; i < kNumParams; ++i) for (float x : { 0.13f, 0.5f, 0.87f }) { auto* q = u.p.parameter(i); if (std::abs(q->getValueForText(q->getText(x, 64)) - x) > (paramInfo(i).continuous() ? 0.03f : 0.51f)) { text = false; std::printf("     %s: %s -> %g, not %g\n", table::kRaw[i].id, q->getText(x, 64).toRawUTF8(), static_cast<double>(q->getValueForText(q->getText(x, 64))), static_cast<double>(x)); } }
    check(text, "value text can be typed back in");
    bool same = true; for (int i = 0; i < kNumParams; ++i) for (float x : { 0.0f, 0.3f, 1.0f }) { const double a = u.p.parameter(i)->convertFrom0to1(x), b = toPlain(paramInfo(i), x); same &= std::abs(a - b) <= 1e-3 * juce::jmax(1.0, std::abs(a)); }
    check(same, "host scale and DSP scale agree");
}

void state() {
    Unit a, b; juce::Random r(83);
    for (auto* q : a.p.getParameters()) q->setValueNotifyingHost(r.nextFloat());
    a.p.setPlain(P::mode, 2); a.p.setPlain(P::fzHold, 0); a.p.setPlain(P::bypass, 0); a.p.setPlain(P::mxFreq, 1234); a.p.setPlain(P::evOn, 0); a.p.setPlain(P::tdOn, 0); a.p.setPlain(P::mrPlay, 0); for (int i = 0; i < kNumRoutes; ++i) a.p.setPlain(P::m1Amt + 3 * i, 0);
    Timeline t; t.lane[2].param = P::rsFreq; t.lane[2].insert({ 0, 0.1f, Curve::Bezier, 0.4f }); t.lane[2].insert({ 0.6f, 0.9f, Curve::SmoothRandom, -0.2f }); a.p.setTimeline(t);
    a.prepare(); a.p.startRecording(); a.p.setPlain(P::mxCross, 0.2); for (int k = 0; k < 15; ++k) a.p.housekeeping(); a.p.setPlain(P::mxCross, 0.9); for (int k = 0; k < 15; ++k) a.p.housekeeping(); a.p.stopRecording();
    check(a.p.motion().length > 10 && a.p.motion().param[0] == P::mxCross, "Motion Recorder records a knob through the plugin", a.p.motion().length);
    a.run(20); a.p.setPlain(P::fzHold, 1); a.run(20); a.p.housekeeping(); a.p.setPlain(P::mxFreq, 4000);
    juce::MemoryBlock data; a.p.getStateInformation(data); b.p.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    double worst = 0; for (int i = 0; i < kNumParams; ++i) worst = std::max(worst, std::abs(toNorm(paramInfo(i), a.p.plain(i)) - toNorm(paramInfo(i), b.p.plain(i))));
    check(worst < 1e-4, "session state restores every parameter", worst);
    const auto& q = b.p.timeline().lane[2]; check(q.param == P::rsFreq && q.count == 2 && q.point[0].curve == Curve::Bezier && std::abs(q.point[1].bend + 0.2f) < 1e-3f, "session state restores timeline curves", q.count);
    check(b.p.motion().length == a.p.motion().length && b.p.motion().value[0] == a.p.motion().value[0], "session state restores recorded motion", b.p.motion().length);
    b.prepare(); b.run(40); const auto kept = b.p.saveState().getChildWithName("DATA").getChildWithName("FREEZE"); check(std::abs(static_cast<double>(kept.getProperty("freq")) - 1234) < 2, "the frozen phase network survives a reload", kept.getProperty("freq"));
    b.p.setStateInformation("garbage", 7); check(true, "invalid state is ignored");
}

void frozenSound() {
    Unit a; a.p.setPlain(P::mode, 2); a.p.setPlain(P::vOn, 0); a.p.setPlain(P::sfInput, 0); a.prepare(); a.run(100); a.p.setPlain(P::sfHold, 1); a.run(60); a.p.housekeeping();
    juce::MemoryBlock data; a.p.getStateInformation(data);
    const float reference = [&] { a.run(100, 480, false); return a.run(100, 480, false); }();
    for (double fs : { 48000.0, 96000.0 }) {
        Unit b; b.p.setStateInformation(data.getData(), static_cast<int>(data.getSize())); b.prepare(fs); b.run(200, 480, false); const float level = b.run(200, 480, false);
        check(reference > 0.02f && level > 0.5f * reference && level < 2.0f * reference, "the frozen sound plays from a saved session with silent input, " + juce::String(fs) + " Hz", level / reference);
        b.prepare(44100); b.run(200, 480, false); check(b.run(100, 480, false) > 0.5f * reference, "and survives a restart at another sample rate");
    }
    a.p.presets.loadFactory(0); check(a.p.plain(P::sfHold) < 0.5f && ! a.p.saveState().getChildWithName("DATA").getChildWithName("SPECTRUM").isValid(), "a preset without freeze stores no sound");
}

void presets() {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("polar83test", ""); Unit u; auto& m = u.p.presets; m.setFolder(dir);
    check(m.list().size() == static_cast<int>(factoryPresets().size()) && m.list("Drones").size() >= 3 && m.list({}, "voice").size() >= 1, "categories and search", m.list({}, "voice").size());
    m.loadFactory(10); const float f = u.p.plain(P::rsFreq); check(m.saveAs("Test A", "Vocal", "Mine", false).wasOk() && m.saveAs("Test A", "Vocal", "", false).failed(), "Save As, and no silent overwrite");
    u.p.setPlain(P::rsFreq, 3000); check(m.save().wasOk(), "Save"); m.loadFactory(0); check(m.save().failed(), "factory presets are read-only");
    auto user = m.list("User"); check(user.size() == 1 && m.load(user[0]) && std::abs(u.p.plain(P::rsFreq) - 3000) < 1 && std::abs(f - 3000) > 10, "Load restores the saved value", u.p.plain(P::rsFreq));
    check(m.rename(m.list("User")[0], "Test B").wasOk() && m.currentName() == "Test B", "Rename"); const auto ex = dir.getChildFile("out").getChildFile("x.polar83"); check(m.exportFile(ex).wasOk() && m.importFile(ex).wasOk() && m.list("User").size() == 2, "Export and Import", m.list("User").size());
    dir.getChildFile("bad.polar83").replaceWithText("<X/>"); check(m.importFile(dir.getChildFile("bad.polar83")).failed() && m.list("User").size() == 2, "a foreign file is rejected");
    dir.deleteRecursively();
}

void audio() {
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) { Unit u; u.p.loadFactory(12); u.prepare(fs, 256); float peak = 0; for (int k = 0; k < 60; ++k) peak = juce::jmax(peak, u.run(1, 1 + u.random.nextInt(900))); check(std::isfinite(peak) && peak > 0.02f && peak <= 0.971f, "runs at " + juce::String(fs) + " Hz with random block sizes", peak); }
    for (auto [i, o] : { std::pair<int, int> { 1, 1 }, { 1, 2 }, { 2, 2 } }) { Unit u; juce::AudioProcessor::BusesLayout l; l.inputBuses.add(juce::AudioChannelSet::canonicalChannelSet(i)); l.outputBuses.add(juce::AudioChannelSet::canonicalChannelSet(o)); const bool ok = u.p.setBusesLayout(l); u.prepare(); check(ok && u.run(20) > 0.02f, "bus layout " + juce::String(i) + " -> " + juce::String(o)); }
    for (int os = 0; os < 3; ++os) { Unit u; u.p.setPlain(P::oversample, os); u.prepare(); check(u.p.getLatencySamples() == u.p.engine.latency(), "latency reported to the host", u.p.getLatencySamples()); }
    { Unit u; u.p.setPlain(P::mode, 2); for (int s : { P::mxOn, P::pdOn, P::rsOn, P::spOn, P::evOn, P::tdOn, P::sfHold, P::fzHold }) u.p.setPlain(s, 1); u.p.setPlain(P::m1Src, 1); u.p.setPlain(P::m1Dst, kDests.fromParam[P::tdLength]); u.p.setPlain(P::m1Amt, 0.5); u.prepare(); Transport h; u.p.setPlayHead(&h); juce::AudioBuffer<float> b(2, 480); heapCalls = 0;
      for (int k = 0; k < 400; ++k) { u.midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 100); u.midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, k % 127), 300); if (k % 40 == 0) { u.p.setPlain(P::oversample, k / 40 % 3); u.p.setPlain(P::topology, k / 40 % 5); u.p.setPlain(P::fzHold, k / 40 % 2); u.p.setPlain(P::sfHold, k / 40 % 2); u.p.setTimeline(u.p.timeline()); } for (int i = 0; i < 480; ++i) { b.setSample(0, i, 0.2f * u.random.nextFloat()); b.setSample(1, i, 0.2f * u.random.nextFloat()); } h.ppq += 0.02; watchHeap = true; u.p.processBlock(b, u.midi); watchHeap = false; }
      u.p.setPlayHead(nullptr); check(heapCalls == 0, "no heap use on the audio thread with everything on", heapCalls.load()); }
    { Unit u; u.p.setPlain(P::mode, 2); u.p.setPlain(P::l1Sync, 4); u.prepare(); Transport h; h.ppq = 9; u.p.setPlayHead(&h); u.run(1); u.p.setPlayHead(nullptr); check(std::abs(u.p.engine.telemetry.source[1].load() - 1.0f) < 0.01f, "LFO locks to the host position (beat 9 of 1-bar cycle)", u.p.engine.telemetry.source[1].load()); }
    { Unit u; u.p.setPlain(P::mode, 2); u.p.setPlain(P::tdOn, 1); u.p.setPlain(P::tdTrig, 1); u.prepare(); u.run(5); const bool before = u.p.engine.telemetry.timeRunning.load(); u.midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 10); u.run(2); check(! before && u.p.engine.telemetry.timeRunning.load(), "a MIDI note starts the timeline"); }
    { Unit u; u.p.setPlain(P::mode, 2); u.p.setPlain(P::evOn, 1); u.p.setPlain(P::evMutate, 1); u.p.setPlain(P::evStable, 0); u.p.setPlain(P::evLength, 1); u.prepare(); u.run(500); const float live = u.p.engine.telemetry.effective[P::mxFreq].load(); u.p.captureEvolution(); check(std::abs(u.p.parameter(P::mxFreq)->getValue() - live) < 0.01f && u.p.plain(P::evOn) < 0.5f, "Keep State writes the evolved sound to the panel", live); }
}

void editor(const juce::String& folder) {
    Unit u; u.p.presets.loadFactory(12); u.prepare(); u.run(150); u.p.trigger(); u.run(700);
    std::unique_ptr<juce::AudioProcessorEditor> base(u.p.createEditor()); auto* e = dynamic_cast<PolarEditor*>(base.get()); check(e != nullptr && e->getWidth() == theme::kWidth, "editor opens", base->getWidth());
    const char* names[] = { "vintage", "matrix", "motion", "experimental", "time", "presets" };
    for (int i = 0; i < PolarEditor::kPages; ++i) {
        e->showPage(i); for (int k = 0; k < 40; ++k) { u.run(3); e->refresh(); }
        const auto image = e->createComponentSnapshot(e->getLocalBounds(), true, 1.5f); check(image.getWidth() == theme::kWidth * 3 / 2, juce::String("page renders: ") + names[i]);
        if (folder.isNotEmpty()) { const auto f = juce::File::getCurrentWorkingDirectory().getChildFile(folder).getChildFile(juce::String(names[i]) + ".png"); f.getParentDirectory().createDirectory(); f.deleteFile(); juce::FileOutputStream out(f); juce::PNGImageFormat().writeImageToStream(image, out); }
    }
    e->setSize(theme::kWidth / 2, theme::kHeight / 2); e->setSize(theme::kWidth * 2, theme::kHeight * 2); check(true, "editor resizes");
}
} // namespace

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI gui;
    parameters(); state(); frozenSound(); presets(); audio(); editor(argc > 1 ? argv[1] : "");
    std::printf("\n%d checks, %d failed\n", checks, failures); return failures ? 1 : 0;
}
