#include "Plugin/ParameterLayout.h"
#include "ph830/Calibration.h"

using namespace juce;
using polar::Unit; using polar::Kind;

static String number(double v, int decimals) { return decimals > 0 ? String(v, decimals) : String(roundToInt(v)); }
static String hz(double v) { return v >= 999.5 ? String(v / 1000.0, 2) + " kHz" : number(v, v < 1 ? 3 : (v < 10 ? 2 : (v < 100 ? 1 : 0))) + " Hz"; }

String sectionOf(int p) {
    const String id(polar::table::kRaw[p].id);
    const std::pair<const char*, const char*> map[] = { { "v_", "PH-830" }, { "gf_", "Loop" }, { "mx_", "Matrix" }, { "pd_", "Distortion" },
        { "rs_", "Resonator" }, { "fz_", "Phase Freeze" }, { "sf_", "Spectral" }, { "sp_", "Spatial" }, { "ev_", "Evolution" }, { "mr_", "Motion" }, { "sq_", "Steps" }, { "td_", "Time Designer" } };
    for (const auto& [prefix, name] : map) if (id.startsWith(prefix)) return name;
    if (id.length() > 2 && id[0] == 'l' && CharacterFunctions::isDigit(id[1])) return "LFO";
    return "Master";
}
String destinationName(int d) {
    if (d <= 0) return "None";
    const int p = polar::kDests.toParam[static_cast<std::size_t>(d)];
    return sectionOf(p) + ": " + polar::table::kRaw[p].name;
}
StringArray choicesOf(int p) {
    const auto info = polar::paramInfo(p);
    StringArray a;
    if (info.kind == Kind::Dest) for (int d = 0; d <= polar::kNumDests; ++d) a.add(destinationName(d));
    else if (info.kind == Kind::Int) for (int v = static_cast<int>(info.min); v <= static_cast<int>(info.max); ++v) a.add(String(v));
    else a.addTokens(info.choices, "|", "");
    return a;
}

String formatValue(int p, double v) {
    const auto info = polar::paramInfo(p);
    if (info.kind == Kind::Int) return String(roundToInt(v));
    if (! info.continuous()) return choicesOf(p)[roundToInt(v)];
    switch (info.unit) {
        case Unit::dB:       return (v > 0.05 ? "+" : "") + String(v, 1) + " dB";
        case Unit::Percent:  return number(v * 100.0, 0) + " %";
        case Unit::Hz:       return hz(v);
        case Unit::Ms:       return v >= 1000 ? String(v / 1000, 2) + " s" : number(v, v < 1 ? 2 : (v < 20 ? 1 : 0)) + " ms";
        case Unit::Sec:      return number(v, v < 1 ? 2 : (v < 20 ? 1 : 0)) + " s";
        case Unit::Octave:   return (v > 0.005 ? "+" : "") + String(v, 2) + " oct";
        case Unit::Semi:     return (v > 0.05 ? "+" : "") + String(v, 1) + " st";
        case Unit::Angle:    return number(v * 180.0, 0) + String::fromUTF8("\xc2\xb0");
        case Unit::Angle360: return number(v * 360.0, 0) + String::fromUTF8("\xc2\xb0");
        case Unit::Times:    return "x " + String(v, 2);
        case Unit::Ten:      return String(v * 10.0, 1);
        case Unit::Shift:    return hz(ph830::cal::knobToHz(v));
        default:             return String(v, 1);
    }
}

static double parse(int p, const String& s) {
    const auto unit = polar::paramInfo(p).unit;
    double v = s.retainCharacters("0123456789.,-").replaceCharacter(',', '.').getDoubleValue();
    if ((unit == Unit::Hz || unit == Unit::Shift) && s.containsIgnoreCase("k")) v *= 1000;
    switch (unit) {
        case Unit::Percent: return v / 100; case Unit::Angle: return v / 180; case Unit::Angle360: return v / 360; case Unit::Ten: return v / 10;
        case Unit::Ms: return s.containsIgnoreCase("s") && ! s.containsIgnoreCase("ms") ? v * 1000 : v;
        case Unit::Shift: return ph830::cal::hzToKnob(v);
        default: return v;
    }
}

AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < polar::kNumParams; ++i) {
        const auto info = polar::paramInfo(i);
        const ParameterID id { info.id, 1 };
        switch (info.kind) {
            case Kind::Lin: case Kind::Log: {
                NormalisableRange<float> range(info.min, info.max);
                if (info.kind == Kind::Log)
                    range = { info.min, info.max, [](float a, float b, float t) { return a * std::pow(b / a, t); },
                              [](float a, float b, float v) { return std::log(v / a) / std::log(b / a); }, [](float a, float b, float v) { return jlimit(a, b, v); } };
                layout.add(std::make_unique<AudioParameterFloat>(id, info.name, range, info.def, AudioParameterFloatAttributes()
                    .withStringFromValueFunction([i](float v, int) { return formatValue(i, v); })
                    .withValueFromStringFunction([i](const String& s) { return static_cast<float>(parse(i, s)); })));
                break;
            }
            case Kind::Int:  layout.add(std::make_unique<AudioParameterInt>(id, info.name, static_cast<int>(info.min), static_cast<int>(info.max), static_cast<int>(info.def))); break;
            case Kind::Bool: layout.add(std::make_unique<AudioParameterBool>(id, info.name, info.def >= 0.5f)); break;
            default:         layout.add(std::make_unique<AudioParameterChoice>(id, info.name, choicesOf(i), static_cast<int>(info.def)));
        }
    }
    return layout;
}
