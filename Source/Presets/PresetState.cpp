#include "Presets/PresetState.h"
#include "Plugin/PluginProcessor.h"

using namespace juce; using namespace polar;

static const char* const kData = "DATA";

void writePresetData(ValueTree& state, const Timeline& t, const MotionData& m, const FreezeSnapshot& f, const Spectrum& sound, const PolarAudioProcessor& p) {
    state.removeChild(state.getChildWithName(kData), nullptr);
    state.setProperty("version", 1, nullptr);
    ValueTree data(kData);
    for (int i = 0; i < Timeline::kLanes; ++i) {
        const auto& lane = t.lane[static_cast<std::size_t>(i)];
        if (lane.param < 0) continue;
        ValueTree v("LANE");
        v.setProperty("index", i, nullptr); v.setProperty("param", table::kRaw[lane.param].id, nullptr); v.setProperty("enabled", lane.enabled, nullptr);
        String pts;
        for (int k = 0; k < lane.count; ++k) { const auto& q = lane.point[static_cast<std::size_t>(k)]; pts << String(q.t, 6) << ',' << String(q.v, 6) << ',' << static_cast<int>(q.curve) << ',' << String(q.bend, 4) << ';'; }
        v.setProperty("points", pts, nullptr);
        data.appendChild(v, nullptr);
    }
    for (std::size_t i = 0; i < m.param.size(); ++i) {
        if (m.param[i] < 0 || m.length < 2) continue;
        ValueTree v("MOTION");
        v.setProperty("index", static_cast<int>(i), nullptr); v.setProperty("param", table::kRaw[m.param[i]].id, nullptr); v.setProperty("length", m.length, nullptr);
        MemoryOutputStream out; for (int k = 0; k < m.length; ++k) out.writeFloat(m.value[i][static_cast<std::size_t>(k)]);
        v.setProperty("values", out.getMemoryBlock().toBase64Encoding(), nullptr);
        data.appendChild(v, nullptr);
    }
    if (f.valid) {
        const auto& s = f.settings; ValueTree v("FREEZE");
        for (const auto& [name, x] : { std::pair<const char*, double> { "config", s.config }, { "stages", s.stages }, { "freq", s.freq }, { "spread", s.spread }, { "line", s.lineOffset }, { "stereo", s.stereoOffset },
              { "feedback", s.feedback }, { "cross", s.cross }, { "twist", s.twist }, { "time", s.timeMs }, { "low", s.lowCut }, { "high", s.highCut }, { "invert", s.invert ? 1.0 : 0.0 } }) v.setProperty(name, x, nullptr);
        data.appendChild(v, nullptr);
    }
    if (sound.valid) {
        ValueTree v("SPECTRUM");
        v.setProperty("rate", sound.sampleRate, nullptr);
        MemoryOutputStream out; for (const auto& row : sound.mag) for (float x : row) out.writeFloat(x);
        v.setProperty("bins", out.getMemoryBlock().toBase64Encoding(), nullptr);
        data.appendChild(v, nullptr);
    }
    for (int r = 0; r < kNumRoutes; ++r) {
        const int d = roundToInt(p.plain(P::m1Dst + 3 * r));
        if (d > 0) data.setProperty("dst" + String(r + 1), table::kRaw[kDests.toParam[static_cast<std::size_t>(d)]].id, nullptr);
    }
    state.appendChild(data, nullptr);
}

void readPresetData(const ValueTree& state, Timeline& t, MotionData& m, FreezeSnapshot& f, Spectrum& sound) {
    sound = Spectrum {};
    t = Timeline {}; m = MotionData {}; f = FreezeSnapshot {};
    for (const auto v : state.getChildWithName(kData)) {
        const int index = v.getProperty("index"), param = findParam(v.getProperty("param").toString().toStdString());
        if (v.hasType("LANE") && isPositiveAndBelow(index, Timeline::kLanes) && param >= 0 && table::kRaw[param].mod) {
            auto& lane = t.lane[static_cast<std::size_t>(index)];
            lane.param = param; lane.enabled = v.getProperty("enabled", true);
            for (const auto& s : StringArray::fromTokens(v.getProperty("points").toString(), ";", "")) {
                const auto q = StringArray::fromTokens(s, ",", "");
                if (q.size() == 4) lane.insert({ jlimit(0.0f, 1.0f, q[0].getFloatValue()), jlimit(0.0f, 1.0f, q[1].getFloatValue()), static_cast<Curve>(jlimit(0, static_cast<int>(Curve::count) - 1, q[2].getIntValue())), jlimit(-1.0f, 1.0f, q[3].getFloatValue()) });
            }
        } else if (v.hasType("MOTION") && isPositiveAndBelow(index, MotionData::kTracks) && param >= 0 && table::kRaw[param].mod) {
            MemoryBlock block; if (! block.fromBase64Encoding(v.getProperty("values").toString())) continue;
            MemoryInputStream in(block, false); auto& row = m.value[static_cast<std::size_t>(index)];
            const int n = jlimit(0, MotionData::kMax, jmin(static_cast<int>(v.getProperty("length")), static_cast<int>(block.getSize() / 4)));
            for (int k = 0; k < n; ++k) { const float x = in.readFloat(); row[static_cast<std::size_t>(k)] = std::isfinite(x) ? jlimit(0.0f, 1.0f, x) : 0.0f; }
            m.param[static_cast<std::size_t>(index)] = param; m.length = jmax(m.length, n);
        } else if (v.hasType("SPECTRUM")) {
            MemoryBlock block; const double rate = v.getProperty("rate", 48000.0);
            if (! block.fromBase64Encoding(v.getProperty("bins").toString()) || block.getSize() < sizeof(sound.mag) || ! (rate >= 8000.0 && rate <= 768000.0)) continue;
            MemoryInputStream in(block, false);
            for (auto& row : sound.mag) for (auto& x : row) { x = in.readFloat(); x = std::isfinite(x) ? jlimit(0.0f, 4096.0f, x) : 0.0f; }
            sound.sampleRate = rate; sound.valid = true;
        } else if (v.hasType("FREEZE")) {
            auto& s = f.settings;
            auto get = [&v](const char* n, double lo, double hi, double def) { const double x = v.getProperty(n, def); return std::isfinite(x) ? jlimit(lo, hi, x) : def; };
            s.config = static_cast<int>(get("config", 0, 5, 0)); s.stages = static_cast<int>(get("stages", 1, 12, 6)); s.freq = get("freq", 30, 12000, 700); s.spread = get("spread", -4, 4, 1);
            s.lineOffset = get("line", -4, 4, 1); s.stereoOffset = get("stereo", -4, 4, 0); s.feedback = get("feedback", -0.98, 0.98, 0.5); s.cross = get("cross", 0, 1, 0); s.twist = get("twist", 0, 1, 0);
            s.timeMs = get("time", 0.02, 60, 0.02); s.lowCut = get("low", 10, 2000, 30); s.highCut = get("high", 300, 18000, 14000); s.invert = get("invert", 0, 1, 0) > 0.5; f.valid = true;
        }
    }
}

void restoreDestinations(const ValueTree& state, PolarAudioProcessor& p) {
    const auto data = state.getChildWithName(kData);
    for (int r = 0; r < kNumRoutes; ++r) {
        const auto key = "dst" + String(r + 1);
        if (! data.hasProperty(key)) continue;
        const int i = findParam(data.getProperty(key).toString().toStdString());
        const int d = i >= 0 ? kDests.fromParam[static_cast<std::size_t>(i)] : 0;
        if (roundToInt(p.plain(P::m1Dst + 3 * r)) != d) p.setPlain(P::m1Dst + 3 * r, d);
    }
}
