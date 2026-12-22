// Single source of truth for every parameter. No JUCE dependency.
#pragma once
#include "Utilities/Dsp.h"
#include <string>

namespace polar {

enum class Kind { Lin, Log, Int, Bool, Choice, Source, Dest };
enum class Unit { None, dB, Percent, Hz, Ms, Sec, Octave, Semi, Angle, Angle360, Times, Ten, Shift, Number };

struct ParamInfo {
    const char* id; const char* name; Kind kind;
    float min, max, def; Unit unit; const char* choices; bool mod;
    bool continuous() const noexcept { return kind == Kind::Lin || kind == Kind::Log; }
};

namespace P {
enum Index : int {
#define PARAM(e, id, name, kind, lo, hi, def, unit, choices, mod) e,
#include "ParamList.inc"
#undef PARAM
    count
};
}
inline constexpr int kNumParams = P::count;
inline constexpr int kNumRoutes = 16;
inline constexpr int kNumLfos = 4;
inline constexpr int kLfoStride = P::l2Type - P::l1Type;
inline constexpr int kNumSteps = 16;

namespace table {
inline constexpr ParamInfo kRaw[] = {
#define PARAM(e, id, name, kind, lo, hi, def, unit, choices, mod) \
    { id, name, Kind::kind, static_cast<float>(lo), static_cast<float>(hi), static_cast<float>(def), Unit::unit, choices, (mod) != 0 },
#include "ParamList.inc"
#undef PARAM
};
constexpr int countMod() { int n = 0; for (const auto& p : kRaw) n += p.mod ? 1 : 0; return n; }
}

enum class ModSource { Off, Lfo1, Lfo2, Lfo3, Lfo4, Envelope, Transient, Steps, Motion1, Motion2, Motion3, Motion4, ModWheel, count };
inline constexpr int kNumSources = static_cast<int>(ModSource::count);
inline constexpr const char* kSourceNames =
    "Off|LFO 1|LFO 2|LFO 3|LFO 4|Envelope|Transient|Steps|Motion 1|Motion 2|Motion 3|Motion 4|Mod Wheel";

/** Modulation destinations: 0 = none, 1..kNumDests = the parameters flagged as modulatable. */
inline constexpr int kNumDests = table::countMod();
struct DestTables { std::array<int, kNumDests + 1> toParam {}; std::array<int, kNumParams> fromParam {}; };
constexpr DestTables makeDests() {
    DestTables t {}; int n = 0; t.toParam[0] = -1;
    for (int i = 0; i < kNumParams; ++i)
        if (table::kRaw[i].mod) { t.toParam[static_cast<std::size_t>(++n)] = i; t.fromParam[static_cast<std::size_t>(i)] = n; }
    return t;
}
inline constexpr DestTables kDests = makeDests();

inline ParamInfo paramInfo(int i) noexcept {
    ParamInfo p = table::kRaw[i];
    if (p.kind == Kind::Source) { p.max = static_cast<float>(kNumSources - 1); p.choices = kSourceNames; }
    if (p.kind == Kind::Dest)   p.max = static_cast<float>(kNumDests);
    return p;
}
inline int findParam(const std::string& id) noexcept {
    for (int i = 0; i < kNumParams; ++i) if (id == table::kRaw[i].id) return i;
    return -1;
}

inline double toPlain(const ParamInfo& p, double norm) noexcept {
    norm = clamp01(norm);
    if (p.kind == Kind::Log) return p.min * std::pow(static_cast<double>(p.max) / p.min, norm);
    const double v = p.min + norm * (static_cast<double>(p.max) - p.min);
    return p.kind == Kind::Lin ? v : std::floor(v + 0.5);
}
inline double toNorm(const ParamInfo& p, double plain) noexcept {
    if (p.kind == Kind::Log) return clamp01(std::log(std::max(plain, 1.0e-9) / p.min) / std::log(static_cast<double>(p.max) / p.min));
    return clamp01((plain - p.min) / (static_cast<double>(p.max) - p.min));
}

/** Values in natural units, as seen by the DSP modules. */
struct Values {
    std::array<double, kNumParams> v {};
    double operator[](int i) const noexcept { return v[static_cast<std::size_t>(i)]; }
    bool on(int i) const noexcept { return (*this)[i] >= 0.5; }
    int choice(int i) const noexcept { return static_cast<int>((*this)[i] + 0.5); }
};

} // namespace polar
