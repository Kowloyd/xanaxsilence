#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Routing/SilenceCore.h"
#include "../Presets/PresetManager.h"

class SilenceProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    SilenceProcessor();
    ~SilenceProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "XAHAX SILENCE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Sound state. Everything except currentPatch() belongs to the message thread.
    xahax::Patch currentPatch() const noexcept;
    enum class Scope { Preset, Everything };
    void applyPatch (const xahax::Patch&, Scope);
    void randomiseNow (xahax::RandomMode, uint32_t groupMask = 0xffffffffu);
    void selectSlot (int slot);
    void copyToOtherSlot();
    int activeSlot() const noexcept { return slot; }

    xahax::Step getStep (int) const noexcept;
    void setStep (int, const xahax::Step&) noexcept;
    juce::RangedAudioParameter& param (int index) const noexcept { return *handles[(size_t) index]; }

    static std::unique_ptr<juce::XmlElement> patchToXml (const xahax::Patch&);
    static bool patchFromXml (const juce::XmlElement&, xahax::Patch&);

    std::atomic<uint64_t> locks { 0 }, evoTargets { 0 }, timeTargets { 0 };
    std::atomic<float> editorZoom { 1.f };
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    xahax::SilenceCore core;

private:
    void timerCallback() override;
    void run (juce::AudioBuffer<float>&, bool bypassed) noexcept;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    std::array<std::atomic<float>*, xahax::kNumParams> raw {};
    std::array<juce::RangedAudioParameter*, xahax::kNumParams> handles {};
    std::array<std::atomic<uint32_t>, 16> steps {};
    juce::AudioBuffer<float> scratch;
    xahax::Patch slots[2], reference, lastRandom; juce::String slotNames[2];
    bool haveRandom = false; int slot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SilenceProcessor)
};
