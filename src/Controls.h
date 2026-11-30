// The panel's own controls (from the Anamnesis 0.3.1 panel): the knob, the lamp list, and the look of the drag bubble.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "Style.h"

class AnmLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AnmLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override { return AnmStyle::font (13.0f); }
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line. Its gold range arc is part of
// the panel's fixed artwork. The bounds are the arc's square (62 x 62 units), so the whole ring can be grabbed.
class AnmKnob : public juce::Slider
{
public:
    AnmKnob (juce::AudioProcessorValueTreeState&, const char* paramId);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A list of choices bound to one choice parameter: choices stacked with a lamp each; the chosen one is lit blue.
class AnmSegments : public juce::Component
{
public:
    AnmSegments (juce::RangedAudioParameter&, juce::StringArray labels);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int selectedIndex() const { return selected; }
    const juce::StringArray& getLabels() const { return labels; }

private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    int selected = 0;
    juce::ParameterAttachment attachment;
};
