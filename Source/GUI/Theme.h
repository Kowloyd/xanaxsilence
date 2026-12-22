#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Palette sampled from the reference photograph: black water, slate mist, teal light.
namespace theme
{
const juce::Colour black { 0xff04070b }, night { 0xff0a1016 }, slate { 0xff2d3a43 }, mist { 0xff42505a }, deep { 0xff0f3647 },
                   teal { 0xff20576c }, foam { 0xff4f8fa3 }, light { 0xff9fd3df }, text { 0xffdbe6ea }, muted { 0xffa3b4bc }, warm { 0xffd2a679 };
constexpr int baseW = 1200, baseH = 850, woodX = 38, woodY = 28;

juce::Font font (float size, bool bold = false);
juce::Image makeBackground (float scale);        // wooden frame plus the photographic surface
void drawKnob (juce::Graphics&, juce::Rectangle<float>, float value, float live, bool bipolar, bool active);

struct Look final : juce::LookAndFeel_V4
{
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getPopupMenuFont() override { return font (15.f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.f, true); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};
}
