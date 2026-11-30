// The Kawanami panel. Laid out at 760 x 516 units in the Anamnesis "gold sections" look (one size, no zoom).
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, the fixed parts of the flow lines, the curve's grid) is a
//     child component drawn once into a stored picture (redrawn only when the window opens);
//   - 30 times a second the panel looks at the controls, and only when something changed it redraws the live areas:
//     the filter-shape curve with its frequency marker, the moving end of the Frequency flow line, the value texts and
//     the dimming of the controls that do nothing at the moment.

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Controls.h"

class RipplesPanel : public juce::Component, private juce::Timer
{
public:
    explicit RipplesPanel (UnofficialRipplesProcessor&);
    ~RipplesPanel() override;

    void paintOverChildren (juce::Graphics&) override;

    // For the check program
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();
    void refresh() { update (true); }
    const juce::String& getValueText (int knobIndex) const { return valueText[knobIndex]; }
    bool isDimmed (const juce::String& id) const;

    // The panel's texts and the room each has (panel units): used by the panel and by the check program.
    struct FitItem { juce::String what, text; juce::Font font; float room; };
    static std::vector<FitItem> fitItems();

    static constexpr int numKnobs = 8;
    static const char* knobId (int i);

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (RipplesPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        RipplesPanel& owner;
    };

    void timerCallback() override { update (false); }
    void update (bool force);
    AnmKnob& knob (const char* id, float cx, float cy, std::function<juce::String (double)> text,
                   std::function<double (const juce::String&)> parse = nullptr);
    AnmSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r);
    void paintBackdrop (juce::Graphics&);
    void paintCurve (juce::Graphics&);
    void paintFrequencyLine (juce::Graphics&);
    float markerX() const;

    UnofficialRipplesProcessor& proc;
    AnmLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<AnmKnob>> knobs;
    std::vector<std::unique_ptr<AnmSegments>> segments;
    juce::String valueText[numKnobs];
    bool dimVca = false, dimEnvelope = false;
    juce::String lastSignature;
};

class RipplesEditor : public juce::AudioProcessorEditor
{
public:
    explicit RipplesEditor (UnofficialRipplesProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    RipplesPanel& getPanel() { return panel; }

private:
    RipplesPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RipplesEditor)
};
