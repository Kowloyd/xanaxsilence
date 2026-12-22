#pragma once
#include "../Plugin/PluginProcessor.h"
#include "Theme.h"

class Panel;
class SilenceEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SilenceEditor (SilenceProcessor&);
    ~SilenceEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void setZoom (float);
private:
    SilenceProcessor& proc; theme::Look look; std::unique_ptr<Panel> panel; juce::TooltipWindow tips { this, 700 };
};
