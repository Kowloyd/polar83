#pragma once
#include "TimeDesigner/TimeDesigner.h"
#include <functional>
#include <utility>

namespace polar {

struct PresetPoint { double seconds, value; Curve curve = Curve::Linear; double bend = 0; };   // natural units
struct PresetLane { int param; std::vector<PresetPoint> points; };
struct FactoryPreset {
    const char* name; const char* category; const char* description;
    std::vector<std::pair<int, double>> values;      // natural units; everything else = default
    std::vector<PresetLane> lanes;
};

inline constexpr const char* kCategories =
    "Vintage PH-830|Classic Phase|Experimental Piano|Metallic|Industrial|Drones|Cinematic|Vocal|Spatial|Extreme";

const std::vector<FactoryPreset>& factoryPresets();
Timeline presetTimeline(const FactoryPreset&);
/** Session settings (bypass, mono check, oversampling) are not part of a preset. */
bool isSessionParam(int i) noexcept;
void applyPreset(const FactoryPreset&, const std::function<void(int, double)>& setPlain);

} // namespace polar
