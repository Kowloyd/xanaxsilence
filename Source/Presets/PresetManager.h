#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "FactoryPresets.h"
#include "../Parameters/Randomizer.h"

class SilenceProcessor;

// Factory bank (read-only, compiled in) and User bank (one file per preset, limited only by disk space).
class PresetManager
{
public:
    explicit PresetManager (SilenceProcessor& p) : proc (p) {}
    static juce::File userFolder();
    static constexpr const char* extension = ".xsilence";

    juce::StringArray userPresets() const;
    juce::String currentName() const { return name; }
    void setCurrentName (const juce::String& n) { name = n; }
    bool currentIsUser() const { return userPresets().contains (name); }

    void loadInit();
    void loadFactory (int index);
    bool loadUser (const juce::String&);
    void step (int direction);                          // previous / next through both banks
    bool save (const juce::String&);                    // writes the current sound under this name
    bool rename (const juce::String& from, const juce::String& to);
    bool remove (const juce::String&);
    bool importFile (const juce::File&);
    bool exportFile (const juce::File&) const;

private:
    bool read (const juce::File&);
    static juce::File fileFor (const juce::String&);
    SilenceProcessor& proc; juce::String name { "Init" };
};
