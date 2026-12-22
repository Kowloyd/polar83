#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters/Params.h"

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
juce::String formatValue(int param, double plain);
juce::StringArray choicesOf(int param);
juce::String destinationName(int dest);          // "Matrix: Phase Frequency"
juce::String sectionOf(int param);
