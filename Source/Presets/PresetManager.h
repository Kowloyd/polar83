#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class PolarAudioProcessor;

/** Factory presets (compiled in) and user presets (one .polar83 file each). Message thread only. */
class PresetManager : public juce::ChangeBroadcaster {
public:
    struct Entry { juce::String name, category, description; int factory = -1; juce::File file; };
    explicit PresetManager(PolarAudioProcessor& p) : processor_(p) {}

    static juce::StringArray categories();
    static juce::File defaultFolder();
    void setFolder(const juce::File& f) { folder_ = f; }                 // used by tests
    juce::File folder() const { return folder_ == juce::File() ? defaultFolder() : folder_; }

    /** All presets; `category` empty = all, "User" = user presets only. */
    juce::Array<Entry> list(const juce::String& category = {}, const juce::String& search = {}) const;

    bool load(const Entry&);
    void loadFactory(int index);
    void step(int direction);                                             // previous / next
    juce::Result saveAs(const juce::String& name, const juce::String& category, const juce::String& description, bool overwrite);
    juce::Result save();                                                  // overwrites the loaded user preset
    juce::Result rename(const Entry&, const juce::String& newName);
    bool remove(const Entry&);                                            // moves the file to the trash
    juce::Result importFile(const juce::File&);
    juce::Result exportFile(const juce::File&);

    juce::String currentName() const { return current_.name.isEmpty() ? "Panel Default" : current_.name; }
    const Entry& current() const noexcept { return current_; }
    void setCurrentName(const juce::String& n) { current_ = {}; current_.name = n; sendChangeMessage(); }

private:
    static juce::Result read(const juce::File&, juce::ValueTree&);
    juce::Result write(const juce::File&, const Entry&);
    PolarAudioProcessor& processor_;
    juce::File folder_;
    Entry current_;
};
