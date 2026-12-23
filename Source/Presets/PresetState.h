#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Engine/PolarEngine.h"

class PolarAudioProcessor;
/** Everything a preset holds besides plain parameters. Parameters are referenced by their text
    id, never by index, so files stay valid when parameters are added in later versions. */
void writePresetData(juce::ValueTree& state, const polar::Timeline&, const polar::MotionData&, const polar::FreezeSnapshot&, const polar::Spectrum&, const PolarAudioProcessor&);
void readPresetData(const juce::ValueTree& state, polar::Timeline&, polar::MotionData&, polar::FreezeSnapshot&, polar::Spectrum&);
void restoreDestinations(const juce::ValueTree& state, PolarAudioProcessor&);
