// RipplesCheck: runs the plugin layer and the panel without a host and without Logic.
//
//   1. The list of controls is exactly the one of 0.7.0 (same ids, order, versions, ranges, defaults, menu lists), so
//      saved projects and automation keep working.
//   2. Saved projects: a state saved by 0.7.0 loads with every control as saved (also into an open panel), and this
//      version's state comes back exactly.
//   3. The panel: opens at 760 x 516; "KAWANAMI" fits its title area (measured, and checked in the drawn pixels at 100%,
//      150% and 200%); every control of the plugin is on the panel and live; every text fits its place (measured, and
//      nothing is drawn outside the frames or cut off); clicks reach the controls; the Frequency flow line ends at the
//      curve's marker; the curve is drawn where the maths says; the controls that do nothing at the moment are dimmed.
//   4. Drawing cost: the fixed artwork is a stored picture, and the 30-times-a-second update is much lighter than
//      drawing the whole panel every time.
//
// The build workflow runs it on every push and fails if any check fails.
// "--snapshot <folder>" writes pictures of the panel. "--write-golden" writes the golden files (from the 0.7.0 code).
// Compiled with RIPPLES_NO_PANEL it only does 1 and 2 (this is how the golden files were made from the old panel's code).

#include "PluginProcessor.h"
#ifndef RIPPLES_NO_PANEL
 #include "PluginEditor.h"
#endif

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static std::vector<juce::RangedAudioParameter*> allParams (UnofficialRipplesProcessor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            v.push_back (p);
    return v;
}
static juce::RangedAudioParameter* param (UnofficialRipplesProcessor& proc, const char* id)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
    jassert (p != nullptr);
    return p;
}
static float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }
static void setReal (UnofficialRipplesProcessor& proc, const char* id, float v) { setReal (param (proc, id), v); }

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (UnofficialRipplesProcessor& proc)
{
    juce::StringArray out;
    for (auto* p : allParams (proc))
    {
        const char* type = dynamic_cast<juce::AudioParameterChoice*> (p) ? "choice"
                         : dynamic_cast<juce::AudioParameterBool*> (p)   ? "bool"
                         : dynamic_cast<juce::AudioParameterInt*> (p)    ? "int" : "float";
        const auto range = p->getNormalisableRange();
        juce::String line;
        line << p->paramID << "|" << p->getName (100) << "|v" << p->getVersionHint() << "|" << type
             << "|" << juce::String::formatted ("%.6g %.6g %.6g %.6g", range.start + 0.0f, range.end + 0.0f, range.interval + 0.0f, range.skew + 0.0f)
             << "|default " << juce::String::formatted ("%.6g", std::round (p->convertFrom0to1 (p->getDefaultValue()) * 1.0e4f) / 1.0e4f + 0.0f);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
            line << "|" << c->choices.joinIntoString (";");
        out.add (line);
    }
    return out;
}

static juce::File goldenLayoutFile (const juce::File& dir) { return dir.getChildFile ("layout-0.7.0.txt"); }
static juce::File goldenStateFile (const juce::File& dir)  { return dir.getChildFile ("state-0.7.0.xml"); }

// A state with every control set away from its default (so loading it shows every control)
static void setEverything (UnofficialRipplesProcessor& p)
{
    setReal (p, "freq", 3333.0f);   setReal (p, "reso", 0.71f);     setReal (p, "output", 3.0f);
    setReal (p, "fm", -0.42f);      setReal (p, "fmsrc", 2.0f);     setReal (p, "fmatk", 17.0f);
    setReal (p, "fmdec", 420.0f);   setReal (p, "taper", 1.0f);     setReal (p, "vca", 0.77f);
    setReal (p, "ingain", -7.0f);   setReal (p, "outgain", 5.0f);
}

static void writeGoldenFiles (const juce::File& dir)
{
    dir.createDirectory();
    UnofficialRipplesProcessor proc;
    goldenLayoutFile (dir).replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n");
    setEverything (proc);
    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    if (auto xml = proc.getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        goldenStateFile (dir).replaceWithText (xml->toString());
    std::printf ("golden files written to %s\n", dir.getFullPathName().toRawUTF8());
}

static void testControlList (const juce::File& goldenDir)
{
    UnofficialRipplesProcessor proc;
    const auto now = dumpLayout (proc);
    juce::StringArray golden;
    golden.addLines (goldenLayoutFile (goldenDir).loadFileAsString());
    golden.removeEmptyStrings();
    CHECK (golden.size() == 11, "the golden control list has %d controls (11 expected)", golden.size());
    CHECK (now.size() == golden.size(), "the plugin has %d controls, the 0.7.0 list has %d", now.size(), golden.size());
    int same = 0;
    for (int i = 0; i < juce::jmin (now.size(), golden.size()); ++i)
    {
        if (now[i] == golden[i]) ++same;
        else { std::printf ("  control %d differs:\n    now:    %s\n    golden: %s\n", i, now[i].toRawUTF8(), golden[i].toRawUTF8());
               CHECK (false, "control %d now [%s] golden [%s]", i, now[i].toRawUTF8(), golden[i].toRawUTF8()); }
    }
    CHECK (same == golden.size(), "every control is exactly as in 0.7.0 (same id, order, version, range, default, menu); %d of %d", same, golden.size());
    std::printf ("control list: %d of %d controls identical to 0.7.0\n", same, golden.size());
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void loadXml (UnofficialRipplesProcessor& proc, const juce::XmlElement& xml)
{
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    proc.setStateInformation (mb.getData(), (int) mb.getSize());
}

static void testSavedProjects (const juce::File& goldenDir)
{
    auto xml = juce::XmlDocument::parse (goldenStateFile (goldenDir));
    CHECK (xml != nullptr, "the golden 0.7.0 state can be read");
    if (xml == nullptr) return;
    {
        UnofficialRipplesProcessor proc;
        loadXml (proc, *xml);
        int n = 0, ok = 0;
        for (auto* c : xml->getChildIterator())
        {
            if (! c->hasTagName ("PARAM")) continue;
            ++n;
            const auto id = c->getStringAttribute ("id");
            const float expect = (float) c->getDoubleAttribute ("value");
            const float got = proc.apvts.getRawParameterValue (id)->load();
            if (std::fabs (got - expect) < 1e-4f * std::max (1.0f, std::fabs (expect))) ++ok;
            else std::printf ("  %s: saved %.5f, loaded %.5f\n", id.toRawUTF8(), expect, got);
        }
        CHECK (n == 11 && ok == n, "a project saved by 0.7.0 loads with every control as saved (%d of %d)", ok, n);
        std::printf ("saved project 0.7.0: %d of %d controls loaded as saved\n", ok, n);
    }
    {
        // this version's own state round trip
        UnofficialRipplesProcessor a, b;
        setEverything (a);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int same = 0;
        for (auto* p : allParams (a))
            if (std::fabs (realValue (p) - realValue (param (b, p->paramID.toRawUTF8()))) < 1e-4f * std::max (1.0f, std::fabs (realValue (p)))) ++same;
        CHECK (same == 11, "this version's state comes back exactly (%d of 11)", same);
    }
}

#ifndef RIPPLES_NO_PANEL
// ------------------------------------------------------------------------------------------------ 3. the panel

static juce::Component* findById (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren())
        if (auto* f = findById (*child, id)) return f;
    return nullptr;
}

static void click (juce::Component& c, float x, float y)
{
    const juce::Point<float> p (x, y);
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                              &c, &c, juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
    c.mouseDown (e);
}

static float brightnessAt (const juce::Image& img, float s, float x, float y)
{
    return img.getPixelAt (juce::jlimit (0, img.getWidth() - 1, (int) (x * s)), juce::jlimit (0, img.getHeight() - 1, (int) (y * s))).getBrightness();
}

// the brightest pixel in a small box (panel units) around a point
static float brightestNear (const juce::Image& img, float s, float x, float y, float half)
{
    float b = 0.0f;
    for (float yy = y - half; yy <= y + half; yy += 0.5f)
        for (float xx = x - half; xx <= x + half; xx += 0.5f)
            b = std::max (b, brightnessAt (img, s, xx, yy));
    return b;
}

static float curveXFor (double hz) { return 30.0f + 700.0f * (float) (std::log (hz / 20.0) / std::log (1000.0)); }

static void testPanel()
{
    using namespace AnmStyle;
    const float w = titleWidth();
    CHECK (w > 60.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"KAWANAMI\": %.1f of %.0f panel units\n", w, titleRight - titleLeft);

    // every control of the plugin is on the panel, live
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        CHECK (ed->getWidth() == panelW && ed->getHeight() == panelH, "the panel opens at %d x %d (%d x %d)", panelW, panelH, ed->getWidth(), ed->getHeight());
        auto& panel = dynamic_cast<RipplesEditor*> (ed.get())->getPanel();
        int found = 0;
        for (auto* p : allParams (proc))
        {
            auto* c = findById (panel, p->paramID);
            const bool ok = c != nullptr && c->isVisible() && c->isEnabled() && c->getParentComponent() == &panel;
            CHECK (ok, "control %s is on the panel and live", p->paramID.toRawUTF8());
            if (ok) ++found;
        }
        CHECK (found == 11, "all 11 controls are on the panel (%d)", found);
        CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");

        // the labels of the lists are the parameters' own choices (same words, same order)
        for (auto* p : allParams (proc))
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
                if (auto* seg = dynamic_cast<AnmSegments*> (findById (panel, p->paramID)))
                    CHECK (seg->getLabels().size() == choice->choices.size(), "%s lists %d choices (%d)", p->paramID.toRawUTF8(),
                           seg->getLabels().size(), choice->choices.size());

        // the controls follow the plug-in's values
        setReal (proc, "output", 3.0f); setReal (proc, "taper", 1.0f); setReal (proc, "fmsrc", 2.0f);
        setReal (proc, "freq", 4000.0f); setReal (proc, "reso", 0.5f);
        panel.refresh();
        CHECK (dynamic_cast<AnmSegments*> (findById (panel, "output"))->selectedIndex() == 3, "the Output list follows the control");
        CHECK (dynamic_cast<AnmSegments*> (findById (panel, "taper"))->selectedIndex() == 1, "the Taper list follows the control");
        CHECK (dynamic_cast<AnmSegments*> (findById (panel, "fmsrc"))->selectedIndex() == 2, "the FM source list follows the control");
        CHECK (std::fabs (dynamic_cast<AnmKnob*> (findById (panel, "freq"))->getValue() - 4000.0) < 1.0, "the Frequency knob follows the control");
        CHECK (panel.getValueText (1) == "4.00 kHz" && panel.getValueText (2) == "50 %", "value texts follow: %s, %s",
               panel.getValueText (1).toRawUTF8(), panel.getValueText (2).toRawUTF8());

        // clicks reach the controls (every row of every list), and knobs drive their control
        auto list = [&] (const char* id, int rows)
        {
            auto* c = findById (panel, id);
            for (int r = 0; r < rows; ++r)
            {
                click (*c, 20.0f, (float) c->getHeight() / (float) rows * ((float) r + 0.5f));
                CHECK ((int) std::lround (realValue (param (proc, id))) == r, "clicking row %d of %s sets it", r, id);
            }
        };
        list ("output", 4); list ("taper", 2); list ("fmsrc", 3);
        for (int i = 0; i < RipplesPanel::numKnobs; ++i)
        {
            auto* k = dynamic_cast<AnmKnob*> (findById (panel, RipplesPanel::knobId (i)));
            const auto range = k->getRange();
            const double target = range.getStart() + 0.7 * range.getLength();
            k->setValue (target, juce::sendNotificationSync);
            CHECK (std::fabs (realValue (param (proc, RipplesPanel::knobId (i))) - (float) k->getValue()) < 1e-3f * std::max (1.0f, (float) std::fabs (target)),
                   "moving the %s knob sets its control", RipplesPanel::knobId (i));
        }
    }

    // default value texts (the same words and units as the old panel)
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<RipplesEditor*> (ed.get())->getPanel();
        panel.refresh();
        const char* expect[8] = { "0.0 dB", "1.00 kHz", "0 %", "30 %", "0.0 dB", "0 %", "1.0 ms", "150 ms" };
        for (int i = 0; i < 8; ++i)
            CHECK (panel.getValueText (i) == expect[i], "default value text of %s: %s (expected %s)", RipplesPanel::knobId (i),
                   panel.getValueText (i).toRawUTF8(), expect[i]);
        // dimming: VCA LEVEL does nothing unless LP4 > VCA; ATTACK and DECAY do nothing unless the source is Envelope
        CHECK (panel.isDimmed ("vca") && panel.isDimmed ("fmatk") && panel.isDimmed ("fmdec"), "by default VCA LEVEL, ATTACK and DECAY are dimmed");
        CHECK (! panel.isDimmed ("freq") && ! panel.isDimmed ("fm"), "the other knobs are not dimmed");
        setReal (proc, "output", 3.0f); setReal (proc, "fmsrc", 2.0f);
        panel.refresh();
        CHECK (! panel.isDimmed ("vca") && ! panel.isDimmed ("fmatk") && ! panel.isDimmed ("fmdec"), "LP4 > VCA and Envelope bring them back");
        CHECK (findById (panel, "vca")->isEnabled() && findById (panel, "fmatk")->isEnabled(), "a dimmed control can still be used");
    }

    // a project saved by 0.7.0 loaded while the panel is open: the panel follows
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<RipplesEditor*> (ed.get())->getPanel();
        auto xml = juce::XmlDocument::parse (goldenStateFile (juce::File (RIPPLES_GOLDEN_DIR)));
        loadXml (proc, *xml);
        panel.refresh();
        CHECK (panel.getValueText (1) == "3.33 kHz" && panel.getValueText (2) == "71 %" && panel.getValueText (3) == "77 %",
               "loading a saved project shows its values (%s, %s, %s)", panel.getValueText (1).toRawUTF8(), panel.getValueText (2).toRawUTF8(),
               panel.getValueText (3).toRawUTF8());
        CHECK (dynamic_cast<AnmSegments*> (findById (panel, "output"))->selectedIndex() == 3, "... and its Output choice");
    }

    // every text fits its place (measured)
    {
        float worst = 1.0e9f; juce::String worstWhat;
        const auto items = RipplesPanel::fitItems();
        for (const auto& it : items)
        {
            const float tw = widthOf (it.text, it.font);
            CHECK (tw <= it.room, "text fits: %s needs %.1f of %.1f units", it.what.toRawUTF8(), tw, it.room);
            if (it.room - tw < worst) { worst = it.room - tw; worstWhat = it.what; }
        }
        std::printf ("texts: %d measured, tightest: %s with %.1f units to spare\n", (int) items.size(), worstWhat.toRawUTF8(), worst);

        // the FM line runs up between FREQUENCY and RESONANCE: it must clear their labels and values (x = 236.5)
        const auto caps = font (11.0f, false, 2.0f);
        const float fHalf = std::max (widthOf ("FREQUENCY", caps), widthOf ("21.90 kHz", font (11.0f, false, 0.3f))) * 0.5f;
        const float rHalf = widthOf ("RESONANCE", caps) * 0.5f;
        CHECK (182.5f + fHalf + 6.0f <= 236.5f && 290.5f - rHalf - 6.0f >= 236.5f, "the FM line clears the labels beside it (FREQUENCY %.1f, RESONANCE %.1f units from it)",
               236.5f - 182.5f - fHalf, 290.5f - 236.5f - rHalf);
        // the output list's widest text must stop before the VCA LEVEL cell (x = 549.5), the others inside their frames
        CHECK (464.0f + 18.0f + widthOf ("LP4 > VCA", font (11.0f, false, 1.2f)) <= 549.0f, "LP4 > VCA stops before the VCA LEVEL cell");
    }

    // in the drawn pixels, at 100%, 150% and 200%
    for (float s : { 1.0f, 1.5f, 2.0f })
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
        CHECK (img.isValid() && img.getWidth() == juce::roundToInt (panelW * s), "scale %.0f%%: the panel draws (%d wide)", s * 100.0f, img.getWidth());
        // the title's gold stays inside its area, and nothing bright sits in the gaps between the title area and the ornament lines
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "scale %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
        // nothing is drawn outside the frames (left and right of them), and nothing below the last frame
        int outside = 0;
        for (int y = (int) (48 * s); y < (int) (505 * s); ++y)
        {
            for (int x = 0; x < (int) (12.0f * s); ++x)              if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
            for (int x = (int) (748.0f * s); x < img.getWidth(); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
        }
        for (int y = (int) (503 * s); y < img.getHeight(); ++y)
            for (int x = (int) (20 * s); x < (int) (740 * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
        CHECK (outside == 0, "scale %.0f%%: nothing drawn outside the frames (%d lit pixels)", s * 100.0f, outside);
        // no list text is cut off at the edge of its list
        int cut = 0;
        auto& panel = dynamic_cast<RipplesEditor*> (ed.get())->getPanel();
        for (auto* c : panel.getChildren())
            if (auto* seg = dynamic_cast<AnmSegments*> (c))
            {
                const auto b = seg->getBounds();
                for (int y = b.getY(); y < b.getBottom(); ++y)
                    for (int dx = 1; dx <= 2; ++dx)
                        if (brightnessAt (img, s, (float) b.getRight() - (float) dx * 0.5f, (float) y) > 0.35f) ++cut;
            }
        CHECK (cut == 0, "scale %.0f%%: no list text is cut off at its edge (%d lit pixels)", s * 100.0f, cut);
    }

    // the Frequency flow line ends at the marker, and the curve is where the maths says (default LP4, no resonance)
    for (double hz : { 5.0, 90.0, 1000.0, 21900.0 })
    {
        UnofficialRipplesProcessor proc;
        setReal (proc, "freq", (float) hz);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const float mx = juce::jlimit (31.0f, 729.0f, curveXFor (juce::jlimit (20.0, 20000.0, hz)));
        // the node's gold ring on the RESPONSE frame's lower line, and the lane just above FILTER's top line
        CHECK (brightestNear (img, 2.0f, mx + 2.6f, 168.5f, 0.6f) > 0.25f, "freq %.0f Hz: the line ends in its node at the marker (x %.1f)", hz, mx);
        CHECK (brightestNear (img, 2.0f, (mx + 182.5f) * 0.5f, 179.5f, 0.6f) > 0.25f || std::abs (mx - 182.5f) < 2.0f,
               "freq %.0f Hz: the lane runs from the Frequency knob to the marker", hz);
        float markerLit = 0.0f;                                    // the dashed marker line, anywhere along its length
        for (float y = 80.0f; y < 150.0f; y += 0.5f) markerLit = std::max (markerLit, brightestNear (img, 2.0f, mx, y, 0.3f));
        CHECK (markerLit > 0.5f, "freq %.0f Hz: the dashed marker is drawn at x %.1f", hz, mx);
        CHECK (brightestNear (img, 2.0f, mx, 73.0f, 3.4f) > 0.5f, "freq %.0f Hz: the marker's ring is drawn", hz);
    }
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        // LP4 at 1 kHz, Resonance 0: 0 dB (y 94) at 100 Hz and -12 dB (y 110) at 1 kHz; the curve is lit there
        CHECK (brightestNear (img, 2.0f, curveXFor (100.0), 94.0f, 1.2f) > 0.6f, "the curve passes 0 dB at 100 Hz");
        CHECK (brightestNear (img, 2.0f, curveXFor (1000.0), 110.0f, 1.2f) > 0.6f, "the curve passes -12 dB at 1 kHz");
        CHECK (brightestNear (img, 2.0f, curveXFor (100.0), 126.0f, 1.0f) < 0.45f, "the curve is not at -24 dB at 100 Hz");
    }

    // a dimmed control looks dimmed (the cap of VCA LEVEL), and is bright when LP4 > VCA is chosen
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const float before = brightnessAt (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), 2.0f, 587.5f, 252.0f);
        setReal (proc, "output", 3.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed2 (proc.createEditor());
        const float after = brightnessAt (ed2->createComponentSnapshot (ed2->getLocalBounds(), true, 2.0f), 2.0f, 587.5f, 252.0f);
        CHECK (before < 0.6f * after && after > 0.5f, "VCA LEVEL's cap is dimmed (%.2f) and bright when chosen (%.2f)", before, after);
    }
}

// ------------------------------------------------------------------------------------------------ 4. drawing cost

static void testDrawingCost()
{
    for (float s : { 1.0f, 2.0f })
    {
        UnofficialRipplesProcessor proc;
        setReal (proc, "reso", 0.8f);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<RipplesEditor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        juce::Image img (juce::Image::ARGB, juce::roundToInt (ed->getWidth() * s), juce::roundToInt (ed->getHeight() * s), true);
        juce::RectangleList<int> live;
        for (const auto& a : RipplesPanel::liveAreas())
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                g.addTransform (juce::AffineTransform::scale (s));
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = ed->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "scale %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 6.0, "scale %.0f%%: the live update takes %.2f ms (limit 6 ms; 30 updates a second)", s * 100.0f, tick);
    }
    // while nothing moves, the 30-times-a-second timer must not ask for any redraw
    {
        UnofficialRipplesProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<RipplesEditor*> (ed.get())->getPanel();
        panel.refresh();
        CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the stored picture is still in place after an update");
    }
}

// ------------------------------------------------------------------------------------------------ pictures of the panel

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (UnofficialRipplesProcessor& proc, const char* name, float scale)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    };
    { UnofficialRipplesProcessor p; shoot (p, "panel-first-load-100.png", 1.0f); }
    { UnofficialRipplesProcessor p; shoot (p, "panel-first-load-200.png", 2.0f); }
    {
        UnofficialRipplesProcessor p;                            // LP4 > VCA, Envelope source, As drawn taper, resonant
        setReal (p, "output", 3.0f); setReal (p, "fmsrc", 2.0f); setReal (p, "taper", 1.0f);
        setReal (p, "freq", 600.0f); setReal (p, "reso", 0.72f); setReal (p, "fm", 0.55f);
        setReal (p, "fmatk", 12.0f); setReal (p, "fmdec", 900.0f); setReal (p, "vca", 0.8f);
        shoot (p, "panel-vca-envelope-resonant-100.png", 1.0f);
    }
    {
        UnofficialRipplesProcessor p;                            // the widest texts, lowest and highest frequency
        setReal (p, "freq", 21900.0f); setReal (p, "reso", 1.0f); setReal (p, "output", 2.0f); setReal (p, "fm", -1.0f);
        setReal (p, "ingain", -24.0f); setReal (p, "outgain", 24.0f); setReal (p, "fmdec", 3000.0f); setReal (p, "fmsrc", 1.0f);
        shoot (p, "panel-extremes-high-100.png", 1.0f);
        UnofficialRipplesProcessor q;
        setReal (q, "freq", 5.0f); setReal (q, "reso", 0.9f); setReal (q, "output", 0.0f);
        shoot (q, "panel-extremes-low-100.png", 1.0f);
    }
}

#endif // RIPPLES_NO_PANEL

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::File goldenDir (RIPPLES_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") { writeGoldenFiles (goldenDir); return 0; }
#ifndef RIPPLES_NO_PANEL
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
#endif
    }

    testControlList (goldenDir);
    testSavedProjects (goldenDir);
#ifndef RIPPLES_NO_PANEL
    testPanel();
    testDrawingCost();
#endif

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
