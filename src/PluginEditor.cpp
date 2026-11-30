#include "PluginEditor.h"

using namespace AnmStyle;

namespace
{
    // Row of the first frames (IN, FILTER, OUTPUTS, OUT) and of the second (FM, ENVELOPE); knob centres
    constexpr float kRowB = 190.5f, kCyB = 244.5f, kRowC = 356.5f, kCyC = 410.5f;
    constexpr float kRing = 31.0f;                              // the gold range arc's radius
    constexpr float kLabelDy = 56.0f, kValueDy = 71.0f;         // label and value baselines under a knob centre
    constexpr float kCellHalf = 38.0f;                          // a knob's cell (label and value room) is this far left and right

    // Knob centres
    constexpr float kInX = 62.5f, kFreqX = 182.5f, kResoX = 290.5f, kVcaX = 587.5f, kOutX = 697.5f;
    constexpr float kFmX = 236.5f, kAtkX = 496.5f, kDecX = 580.5f;

    // The response curve (panel units) and its frequency axis, 20 Hz to 20 kHz
    constexpr float kCurveX = 30.0f, kCurveY = 62.0f, kCurveW = 700.0f, kCurveH = 96.0f;
    constexpr float kRespBottom = 168.5f;                       // the RESPONSE frame's lower line
    constexpr float kLane = 179.5f;                             // the Frequency line's lane between RESPONSE and FILTER
    constexpr int kTaperX = 334, kSourceX = 286;                 // the lists
    constexpr float kDbLo = -48.0f, kDbHi = 24.0f;

    const juce::Font& capsFont() { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& rowFont()  { static const juce::Font f = font (11.0f, false, 1.5f); return f; }
    const juce::Font& listFont() { static const juce::Font f = font (11.0f, false, 1.2f); return f; }
    const juce::Font& labelFont() { static const juce::Font f = font (11.0f, false, 1.2f); return f; }   // knob labels (narrower than the section titles: the cells are 76 units wide)

    float curveX (double hz)
    {
        return kCurveX + kCurveW * (float) (std::log (hz / 20.0) / std::log (1000.0));
    }
    float curveY (double db)
    {
        return kCurveY + kCurveH - (float) ((juce::jlimit ((double) kDbLo, (double) kDbHi, db) - kDbLo) / (kDbHi - kDbLo)) * kCurveH;
    }

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, float w = 0.9f, bool dotted = false)
    {
        g.setColour (gold());
        if (! dotted)
        {
            g.strokePath (p, juce::PathStrokeType (w));
            return;
        }
        juce::Path d;
        const float dash[2] = { 2.0f, 2.5f };
        juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    juce::String hzText (double v)
    {
        return v < 1000.0 ? juce::String (v, v < 100.0 ? 1 : 0) + " Hz" : juce::String (v / 1000.0, 2) + " kHz";
    }
    juce::String pctText (double v) { return juce::String ((int) std::lround (v * 100.0)) + " %"; }
    juce::String dbText (double v)  { return juce::String (v, 1) + " dB"; }
    juce::String msText (double v)
    {
        return v < 10.0 ? juce::String (v, 1) + " ms" : v < 1000.0 ? juce::String ((int) std::lround (v)) + " ms" : juce::String (v / 1000.0, 2) + " s";
    }
    double parsePct (const juce::String& s) { return s.getDoubleValue() / 100.0; }
    double parseHz (const juce::String& s) { const double v = s.getDoubleValue(); return s.containsIgnoreCase ("k") ? v * 1000.0 : v; }

    struct KnobInfo { const char* id; const char* label; float x, y; };
    const KnobInfo kKnobs[RipplesPanel::numKnobs] = {
        { "ingain",  "IN GAIN",     kInX,   kCyB }, { "freq",  "FREQUENCY", kFreqX, kCyB }, { "reso",  "RESONANCE", kResoX, kCyB },
        { "vca",     "VCA LEVEL",   kVcaX,  kCyB }, { "outgain", "OUT GAIN",    kOutX, kCyB },
        { "fm",      "FM AMOUNT",   kFmX,   kCyC }, { "fmatk", "ATTACK",    kAtkX,  kCyC }, { "fmdec", "DECAY",     kDecX,  kCyC } };
}

const char* RipplesPanel::knobId (int i) { return kKnobs[i].id; }

// ================================================================================================ panel

RipplesPanel::RipplesPanel (UnofficialRipplesProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // In
    knob ("ingain", kInX, kCyB, dbText);
    // Filter
    knob ("freq", kFreqX, kCyB, hzText, parseHz);
    knob ("reso", kResoX, kCyB, pctText, parsePct);
    segs ("taper", { "SMOOTH", "AS DRAWN" }, { kTaperX, (int) kCyB - 16, 86, 40 });
    // Outputs
    segs ("output", { "LP2", "LP4", "BP2", "LP4 > VCA" }, { 464, (int) kCyB - 40, 84, 80 });
    knob ("vca", kVcaX, kCyB, pctText, parsePct);
    // Out
    knob ("outgain", kOutX, kCyB, dbText);
    // FM
    knob ("fm", kFmX, kCyC, pctText, parsePct);
    segs ("fmsrc", { "SIDECHAIN", "OWN INPUT", "ENVELOPE" }, { kSourceX, (int) kCyC - 29, 100, 66 });
    // Envelope
    knob ("fmatk", kAtkX, kCyC, msText);
    knob ("fmdec", kDecX, kCyC, msText);

    update (true);
    startTimerHz (30);
}

RipplesPanel::~RipplesPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

AnmKnob& RipplesPanel::knob (const char* id, float cx, float cy, std::function<juce::String (double)> text,
                             std::function<double (const juce::String&)> parse)
{
    knobs.push_back (std::make_unique<AnmKnob> (proc.apvts, id));
    auto& k = *knobs.back();
    k.setBounds (juce::roundToInt (cx - kRing), juce::roundToInt (cy - kRing), 62, 62);
    k.setComponentID (id);
    k.textFromValueFunction = text;
    if (parse) k.valueFromTextFunction = parse;
    addAndMakeVisible (k);
    return k;
}

AnmSegments& RipplesPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
    jassert (prm != nullptr);
    segments.push_back (std::make_unique<AnmSegments> (*prm, std::move (labels)));
    auto& s = *segments.back();
    s.setBounds (r);
    s.setComponentID (id);
    addAndMakeVisible (s);
    return s;
}

bool RipplesPanel::isDimmed (const juce::String& id) const
{
    return (id == "vca" && dimVca) || ((id == "fmatk" || id == "fmdec") && dimEnvelope);
}

// The Frequency marker's place on the curve (the frequency is clamped to the curve's range)
float RipplesPanel::markerX() const
{
    const double hz = (double) *proc.apvts.getRawParameterValue ("freq");
    return juce::jlimit (kCurveX + 1.0f, kCurveX + kCurveW - 1.0f, curveX (juce::jlimit (20.0, 20000.0, hz)));
}

// Looks at the controls; when something changed (value texts, dimming, the curve), the live areas are redrawn.
void RipplesPanel::update (bool force)
{
    juce::String sig;
    for (int i = 0; i < numKnobs; ++i)
    {
        if (auto* k = knobs[(size_t) i].get())
            valueText[i] = k->getTextFromValue (k->getValue());
        sig << valueText[i] << '|';
    }
    const int out = juce::jlimit (0, 3, (int) std::lround (*proc.apvts.getRawParameterValue ("output")));
    const int src = juce::jlimit (0, 2, (int) std::lround (*proc.apvts.getRawParameterValue ("fmsrc")));
    dimVca = out != 3;
    dimEnvelope = src != 2;
    sig << out << src << (int) std::lround (*proc.apvts.getRawParameterValue ("taper"));
    // the curve follows the values themselves, not their rounded texts
    for (const char* id : { "freq", "reso", "vca" })
        sig << '|' << juce::String (*proc.apvts.getRawParameterValue (id), 5);

    if (force || sig != lastSignature)
    {
        lastSignature = sig;
        for (const auto& r : liveAreas()) repaint (r);
    }
}

juce::Array<juce::Rectangle<int>> RipplesPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    a.add ({ 28, 60, 704, 100 });                                       // the curve, with its Frequency marker
    a.add ({ 170, 164, 566, 30 });                                      // the moving end of the Frequency line
    for (int i = 0; i < numKnobs; ++i)                                  // the value texts
        a.add ({ juce::roundToInt (kKnobs[i].x - kCellHalf), juce::roundToInt (kKnobs[i].y + kValueDy - 13.0f), 76, 18 });
    for (int i : { 3, 6, 7 })                                           // the cells of the knobs that can be dimmed
        a.add ({ juce::roundToInt (kKnobs[i].x - kCellHalf), juce::roundToInt (kKnobs[i].y - 33.0f), 76, 112 });
    return a;
}

std::vector<RipplesPanel::FitItem> RipplesPanel::fitItems()
{
    std::vector<FitItem> v;
    const float cell = 2.0f * kCellHalf;
    for (int i = 0; i < numKnobs; ++i)
        v.push_back ({ juce::String ("label ") + kKnobs[i].label, kKnobs[i].label, labelFont(), cell });
    // the widest value each knob can show
    const juce::String widest[numKnobs] = { "-24.0 dB", "21.90 kHz", "100 %", "100 %", "-24.0 dB", "-100 %", "100 ms", "3.00 s" };
    for (int i = 0; i < numKnobs; ++i)
        v.push_back ({ juce::String ("value ") + kKnobs[i].label, widest[i], font (11.0f), cell });
    // lists: the text starts 18 units into its list
    struct L { const char* what; const char* t; float room; };
    const L ls[] = { { "SMOOTH", "SMOOTH", 68 }, { "AS DRAWN", "AS DRAWN", 68 }, { "LP2", "LP2", 66 }, { "LP4 > VCA", "LP4 > VCA", 66 },
                     { "SIDECHAIN", "SIDECHAIN", 80 }, { "OWN INPUT", "OWN INPUT", 80 }, { "ENVELOPE", "ENVELOPE", 80 } };
    for (const auto& l : ls) v.push_back ({ juce::String ("list ") + l.what, l.t, listFont(), l.room });
    v.push_back ({ "row title TAPER", "TAPER", rowFont(), 80.0f });
    v.push_back ({ "row title SOURCE", "SOURCE", rowFont(), 90.0f });
    v.push_back ({ "caption", "SMALL-SIGNAL SHAPE, NOT A MEASUREMENT", font (11.0f, false, 1.2f), 380.0f });
    v.push_back ({ "header left", "PARTICLEDOTS", font (11.0f, false, 2.5f), 200.0f });
    v.push_back ({ "header right (beside the ornament line)", "FOUR-POLE FILTER", font (11.0f, false, 2.5f), 738.0f - ornamentRightEnd - 12.0f });
    return v;
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void RipplesPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header
    textIn (g, "KAWANAMI", titleFont(), 380.0f, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (ornamentLeftStart, 24.6f, ornamentLeftEnd - ornamentLeftStart, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, ornamentRightEnd - ornamentRightStart, 0.8f);
    g.fillEllipse (ornamentLeftStart - 1.8f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (ornamentRightEnd - 1.8f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);
    textAt (g, "FOUR-POLE FILTER", 738.0f, 29.0f, muted(), 11.0f, juce::Justification::centredRight, false, 2.5f);

    // Section frames, each with its title set into the top line
    struct Frame { float x, y, w, h; const char* title; };
    const Frame frames[] = { { 14.5f, 48.5f, 731, 120, "RESPONSE" },
                             { 14.5f, kRowB, 96, 144, "IN" },
                             { 132.5f, kRowB, 296, 144, "FILTER" },
                             { 450.5f, kRowB, 177, 144, "OUTPUTS" },
                             { 649.5f, kRowB, 96, 144, "OUT" },
                             { 132.5f, kRowC, 296, 144, "FM" },
                             { 450.5f, kRowC, 177, 144, "ENVELOPE" } };
    for (const auto& f : frames)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String t (f.title);
        const float tw = widthOf (t, capsFont());
        const float tx = f.x + f.w * 0.5f - tw * 0.5f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // The curve's frame, grid and labels (the curve itself is live)
    g.setColour (gold().withAlpha (0.6f));
    g.drawRoundedRectangle (kCurveX + 0.5f, kCurveY + 0.5f, kCurveW - 1.0f, kCurveH - 1.0f, 4.0f, 0.6f);
    const auto gridFont = font (11.0f, false, 0.8f);
    for (double hz : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (gold().withAlpha (0.25f));
        g.fillRect (curveX (hz) - 0.3f, kCurveY + 1.0f, 0.6f, kCurveH - 2.0f);
        textIn (g, hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + " kHz" : juce::String ((int) hz) + " Hz",
                gridFont, curveX (hz) + 4.0f, kCurveY + kCurveH - 5.0f, muted(), juce::Justification::centredLeft);
    }
    for (double db : { -36.0, -24.0, -12.0, 0.0, 12.0 })
    {
        g.setColour (gold().withAlpha (db == 0.0 ? 0.5f : 0.22f));
        g.fillRect (kCurveX + 1.0f, curveY (db) - 0.3f, kCurveW - 2.0f, 0.6f);
        textIn (g, juce::String ((int) db) + " dB", gridFont, kCurveX + 6.0f, curveY (db) - 3.0f, muted(), juce::Justification::centredLeft);
    }
    textAt (g, "SMALL-SIGNAL SHAPE, NOT A MEASUREMENT", kCurveX + kCurveW - 6.0f, kCurveY + 12.0f, muted(), 11.0f,
            juce::Justification::centredRight, false, 1.2f);

    // The fixed parts of the flow lines. Audio runs IN > FILTER > OUTPUTS > OUT.
    for (const auto& s : { std::pair<float, float> { 110.5f, 132.5f }, { 428.5f, 450.5f }, { 627.5f, 649.5f } })
    {
        stroke (g, run ({ { s.first, kCyB }, { s.second, kCyB } }));
        node (g, s.first, kCyB);
        node (g, s.second, kCyB);
    }
    stroke (g, run ({ { kFreqX, kCyB - kRing }, { kFreqX, kRowB } }));                                  // Frequency, up to the frame's edge
    node (g, kFreqX, kRowB);
    stroke (g, run ({ { kFmX, kCyC - kRing }, { kFmX, kCyB }, { kFreqX + kRing, kCyB } }));            // FM amount moves the frequency
    node (g, kFmX, kRowC);
    node (g, kFmX, kRowB + 144.0f);
    node (g, kFreqX + kRing, kCyB);
    stroke (g, run ({ { 390.0f, kCyC + 22.0f }, { 450.5f, kCyC + 22.0f } }), 0.9f, true);              // the Envelope source takes attack and decay
    node (g, 428.5f, kCyC + 22.0f);
    node (g, 450.5f, kCyC + 22.0f);

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end, and their labels
    for (const auto& k : kKnobs)
    {
        juce::Path arc;
        arc.addCentredArc (k.x, k.y, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.x - d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.x + d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.label, labelFont(), k.x, k.y + kLabelDy, text(), juce::Justification::centred);
    }

    // Row titles
    textIn (g, "TAPER", rowFont(), (float) kTaperX, kCyB - 24.0f, goldText(), juce::Justification::centredLeft);
    textIn (g, "SOURCE", rowFont(), (float) kSourceX, kCyC - 33.0f, goldText(), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------ live drawing

void RipplesPanel::paintCurve (juce::Graphics& g)
{
    // The shape of the filter at the current settings (small-signal maths: see ripples::response), not a measurement.
    const double hz = (double) *proc.apvts.getRawParameterValue ("freq"), q = (double) *proc.apvts.getRawParameterValue ("reso");
    const bool smooth = *proc.apvts.getRawParameterValue ("taper") < 0.5f;
    const auto out = (ripples::Output) juce::jlimit (0, 3, (int) std::lround (*proc.apvts.getRawParameterValue ("output")));
    const double iReso = ripples::resoCurrent (q, smooth), iVca = (double) *proc.apvts.getRawParameterValue ("vca") * ripples::kIVcaMax;

    juce::Path path;
    const int W = (int) kCurveW;
    for (int i = 0; i <= W; i += 2)
    {
        const double f = 20.0 * std::pow (1000.0, (double) i / W);
        const double mag = std::abs (ripples::response (out, f, hz, iReso, iVca));
        const float y = curveY (20.0 * std::log10 (std::max (mag, 1e-6))), x = kCurveX + (float) i;
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float> (kCurveX + 1.0f, kCurveY + 1.0f, kCurveW - 2.0f, kCurveH - 2.0f).toNearestInt());
    g.setColour (text());
    g.strokePath (path, juce::PathStrokeType (1.6f));
    // the Frequency marker: a dashed cream line with a ring, like the Spread head of Anamnesis
    const float mx = markerX();
    juce::Path line, dashed;
    line.startNewSubPath (mx, kCurveY + 14.0f);
    line.lineTo (mx, kCurveY + kCurveH - 1.0f);
    const float dash[2] = { 3.0f, 2.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dash, 2);
    g.fillPath (dashed);
    g.drawEllipse (mx - 3.0f, kCurveY + 8.0f, 6.0f, 6.0f, 1.1f);
    g.restoreState();
}

void RipplesPanel::paintFrequencyLine (juce::Graphics& g)
{
    // From the Frequency knob up through FILTER's top edge, along its lane, to the marker on the curve
    const float mx = markerX();
    if (std::abs (mx - kFreqX) < 1.0f)
        stroke (g, run ({ { kFreqX, kRowB }, { kFreqX, kRespBottom } }));
    else
        stroke (g, run ({ { kFreqX, kRowB }, { kFreqX, kLane }, { mx, kLane }, { mx, kRespBottom } }));
    node (g, mx, kRespBottom);
    node (g, kFreqX, kRowB);
}

void RipplesPanel::paintOverChildren (juce::Graphics& g)
{
    paintCurve (g);
    paintFrequencyLine (g);

    // Values under the knobs
    for (int i = 0; i < numKnobs; ++i)
        textAt (g, valueText[i], kKnobs[i].x, kKnobs[i].y + kValueDy, muted(), 11.0f, juce::Justification::centred, false, 0.3f);

    // A control that does nothing at the moment is dimmed (it can still be used and automated)
    for (int i : { 3, 6, 7 })
        if (isDimmed (kKnobs[i].id))
        {
            g.setColour (panel().withAlpha (1.0f - dimAlpha));
            g.fillRect (juce::Rectangle<float> (kKnobs[i].x - kCellHalf, kKnobs[i].y - 33.0f, 2.0f * kCellHalf, 112.0f));
        }
}

// ================================================================================================ editor

RipplesEditor::RipplesEditor (UnofficialRipplesProcessor& p) : juce::AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    setResizable (false, false);
    setSize (panelW, panelH);
}

void RipplesEditor::paint (juce::Graphics& g) { g.fillAll (window()); }

void RipplesEditor::resized() { panel.setBounds (0, 0, getWidth(), getHeight()); }
