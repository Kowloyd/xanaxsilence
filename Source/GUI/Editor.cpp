#include "Editor.h"
using namespace xahax;
using juce::Rectangle;

// ---- controls: every one is bound to a real parameter ----------------------------------------------------------------
class TargetTag final : public juce::Button      // small L / E / T switch under a knob
{
public:
    TargetTag (std::atomic<uint64_t>& m, uint64_t b, const juce::String& t, juce::Colour c) : Button (t), mask (m), bits (b), colour (c) {}
    void clicked() override { if (isOn()) mask.fetch_and (~bits); else mask.fetch_or (bits); repaint(); }
    bool isOn() const { return (mask.load() & bits) == bits; }
    void refresh() { if (isOn() != shown) repaint(); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        shown = isOn(); const auto r = getLocalBounds().toFloat().reduced (1.f);
        g.setColour (shown ? colour : theme::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 2.f);
        if (! shown) { g.setColour (over || hasKeyboardFocus (true) ? theme::light : theme::mist); g.drawRoundedRectangle (r, 2.f, 1.f); }
        g.setColour (shown ? theme::black : theme::muted); g.setFont (theme::font (11.f, true)); g.drawText (getName(), getLocalBounds(), juce::Justification::centred, false);
    }
private:
    std::atomic<uint64_t>& mask; uint64_t bits; juce::Colour colour; bool shown = false;
};

class Knob final : public juce::Component
{
    struct Dial final : juce::Slider
    {
        Dial (Knob& k) : owner (k) {}
        void paint (juce::Graphics& g) override { owner.paintDial (g); }
        Knob& owner;
    };
public:
    Knob (SilenceProcessor& p, int index, const juce::String& shortName) : proc (p), id (index), title (shortName), dial (*this),
        att (p.apvts, params()[(size_t) index].id, dial)
    {
        const auto& d = params()[(size_t) id];
        dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        dial.setMouseDragSensitivity (190); dial.setDoubleClickReturnValue (true, d.def); dial.setTitle (d.name); dial.setTooltip (d.name); dial.setWantsKeyboardFocus (true);
        dial.onValueChange = [this] { text(); }; addAndMakeVisible (dial);
        value.setJustificationType (juce::Justification::centred); value.setFont (theme::font (13.f)); value.setColour (juce::Label::textColourId, theme::light);
        value.setEditable (false, true, true); value.setMinimumHorizontalScale (0.8f); value.setTooltip ("Double-click to type a value");
        value.onTextChange = [this] { auto& q = proc.param (id); q.beginChangeGesture(); q.setValueNotifyingHost (q.getValueForText (value.getText())); q.endChangeGesture(); text(); };
        addAndMakeVisible (value);
        const auto tag = [&] (std::atomic<uint64_t>& m, const char* t, const char* tip, juce::Colour c) { auto* b = tags.add (new TargetTag (m, bit (id), t, c)); b->setTooltip (juce::String (d.name) + tip); b->setTitle (juce::String (d.name) + tip); addAndMakeVisible (b); };
        if (d.rnd) tag (proc.locks, "L", ": lock against Random and Mutation", theme::muted);
        if (d.mod) { tag (proc.evoTargets, "E", ": moved by Evolution", theme::light); tag (proc.timeTargets, "T", ": moved by the Time Designer", theme::warm); }
        text();
    }
    void text() { if (! value.isBeingEdited()) value.setText (proc.param (id).getCurrentValueAsText(), juce::dontSendNotification); }
    void resized() override
    {
        auto r = getLocalBounds(); r.removeFromTop (15);
        auto t = r.removeFromBottom (tags.isEmpty() ? 0 : 16); value.setBounds (r.removeFromBottom (16)); dial.setBounds (r);
        const int w = 17, total = w * tags.size(); int x = (getWidth() - total) / 2; for (auto* b : tags) { b->setBounds (x, t.getY() + 1, w - 1, 15); x += w; }
    }
    void paint (juce::Graphics& g) override { g.setColour (theme::text); g.setFont (theme::font (13.5f)); g.drawFittedText (title, 0, 0, getWidth(), 15, juce::Justification::centred, 1, 0.75f); }
    void paintDial (juce::Graphics& g)
    {
        const auto& d = params()[(size_t) id]; const bool targeted = d.mod && ((proc.evoTargets.load() | proc.timeTargets.load()) & bit (id));
        shownLive = targeted ? proc.core.live[(size_t) id].load() : -1.f;
        theme::drawKnob (g, dial.getLocalBounds().toFloat().withSizeKeepingCentre (std::min ((float) dial.getWidth() - 7.f, (float) dial.getHeight()), (float) dial.getHeight()), proc.param (id).getValue(), shownLive, d.min < 0, on);
        if (dial.hasKeyboardFocus (true)) { g.setColour (theme::light); g.drawRoundedRectangle (dial.getLocalBounds().toFloat().reduced (1), 4, 1); }
    }
    void refresh (bool engineOn)
    {
        const auto& d = params()[(size_t) id]; const bool targeted = d.mod && ((proc.evoTargets.load() | proc.timeTargets.load()) & bit (id));
        const float l = targeted ? proc.core.live[(size_t) id].load() : -1.f;
        if (engineOn != on || std::abs (l - shownLive) > 0.002f) { on = engineOn; dial.repaint(); }
        for (auto* t : tags) t->refresh();
    }
    int index() const { return id; }
private:
    SilenceProcessor& proc; int id; juce::String title; Dial dial; juce::Label value; juce::OwnedArray<TargetTag> tags;
    juce::AudioProcessorValueTreeState::SliderAttachment att; bool on = true; float shownLive = -1.f;
};

struct Toggle final : juce::TextButton
{
    Toggle (SilenceProcessor& p, int id, const juce::String& t) : TextButton (t), att (p.apvts, params()[(size_t) id].id, *this)
    { setClickingTogglesState (true); setTooltip (params()[(size_t) id].name); setTitle (params()[(size_t) id].name); }
    juce::AudioProcessorValueTreeState::ButtonAttachment att;
};
struct Momentary final : juce::TextButton        // parameter is 1 while held; the DSP reacts to the rising edge
{
    Momentary (SilenceProcessor& p, int id, const juce::String& t) : TextButton (t), par (p.param (id)) { setTooltip (params()[(size_t) id].name); setTitle (params()[(size_t) id].name); }
    void buttonStateChanged() override { if (isDown() != held) { held = isDown(); par.beginChangeGesture(); par.setValueNotifyingHost (held ? 1.f : 0.f); par.endChangeGesture(); } }
    juce::RangedAudioParameter& par; bool held = false;
};
struct Choice final : juce::ComboBox
{
    Choice (SilenceProcessor& p, int id)
    {
        addItemList (juce::StringArray::fromTokens (params()[(size_t) id].choices, "|", ""), 1); setTooltip (params()[(size_t) id].name); setTitle (params()[(size_t) id].name);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, params()[(size_t) id].id, *this);
    }
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// ---- 16-step pattern -------------------------------------------------------------------------------------------------
class StepGrid final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (SilenceProcessor& p) : proc (p) { setTooltip ("Pad: gap on or off.  Dot: accent.  Bars: drag for probability (left) and gate length (right)."); setTitle ("Negative Space steps"); }
    void refresh() { const int s = proc.core.negative.stepIndex.load(), l = (int) proc.currentPatch().v[kNsLen]; uint32_t h = 0; for (int i = 0; i < 16; ++i) { const auto q = proc.getStep (i); h = hash32 (h, (uint32_t) (q.on + 2 * q.accent), (uint32_t) (q.prob * 255) * 256 + (uint32_t) (q.gate * 255)); } if (s != play || l != len || h != sum) { play = s; len = l; sum = h; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        g.setFont (theme::font (12.5f)); g.setColour (theme::muted);
        g.drawText ("Gap", 0, 0, 44, 26, juce::Justification::centredLeft); g.drawText ("Accent", 0, 27, 44, 14, juce::Justification::centredLeft); g.drawText ("Prob", 0, 43, 44, 15, juce::Justification::centredLeft); g.drawText ("Gate", 0, 58, 44, 15, juce::Justification::centredLeft);
        for (int i = 0; i < 16; ++i)
        {
            const auto s = proc.getStep (i); const bool in = i < len; const float al = in ? 1.f : 0.3f; const auto c = cell (i).toFloat();
            const auto pad = c.withHeight (26.f);
            g.setColour (theme::black.withAlpha (0.8f)); g.fillRoundedRectangle (pad, 3.f);
            const auto face = pad.reduced (1.5f);
            g.setGradientFill (juce::ColourGradient::vertical ((s.on ? theme::foam : juce::Colour (0xff27323b)).withMultipliedAlpha (al), face.getY(), (s.on ? theme::teal : juce::Colour (0xff141b21)).withMultipliedAlpha (al), face.getBottom()));
            g.fillRoundedRectangle (face, 2.2f);
            if (i == play && in) { g.setColour (theme::text); g.drawRoundedRectangle (pad.reduced (0.6f), 3.f, 1.6f); }
            g.setColour ((s.on ? juce::Colours::white : theme::muted).withMultipliedAlpha (al)); g.setFont (theme::font (12.f, i % 4 == 0)); g.drawText (juce::String (i + 1), pad, juce::Justification::centred, false);
            const auto dot = Rectangle<float> (9, 9).withCentre ({ c.getCentreX(), 34.f });
            g.setColour ((s.accent ? theme::warm : theme::mist).withMultipliedAlpha (al)); if (s.accent) g.fillEllipse (dot); else g.drawEllipse (dot.reduced (0.6f), 1.1f);
            for (int k = 0; k < 2; ++k)
            {
                const auto b = bar (i, k).toFloat(); g.setColour (theme::black.withAlpha (0.75f)); g.fillRoundedRectangle (b, 2.f);
                const float v = k ? s.gate : s.prob; g.setColour ((s.on ? (k ? theme::foam : theme::light) : theme::mist).withMultipliedAlpha (al)); g.fillRoundedRectangle (b.reduced (1).withTrimmedTop ((b.getHeight() - 2) * (1 - v)), 1.5f);
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = -1; for (int i = 0; i < 16; ++i) if (cell (i).expanded (2, 0).contains (e.getPosition()))
        {
            auto s = proc.getStep (i);
            if (e.y < 27) { if (e.mods.isPopupMenu()) s.accent = ! s.accent; else s.on = ! s.on; paintOn = s.on; drag = i; part = 0; }
            else if (e.y < 42) s.accent = ! s.accent;
            else { drag = i; part = e.x < cell (i).getCentreX() ? 1 : 2; proc.setStep (i, s); mouseDrag (e); return; }
            proc.setStep (i, s); repaint();
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        if (part == 0) { if (e.mouseWasDraggedSinceMouseDown() && ! e.mods.isPopupMenu()) for (int i = 0; i < 16; ++i) if (cell (i).getX() <= e.x && e.x < cell (i).getRight()) { auto s = proc.getStep (i); s.on = paintOn; proc.setStep (i, s); } }
        else { const auto b = bar (drag, part - 1); const float v = clamp01 (1.f - (float) (e.y - b.getY()) / (float) b.getHeight()); auto s = proc.getStep (drag); (part == 1 ? s.prob : s.gate) = std::max (0.02f, v); proc.setStep (drag, s); }
        repaint();
    }
private:
    Rectangle<int> cell (int i) const { const float w = (float) (getWidth() - 46) / 16.f; return Rectangle<float> (46.f + w * (float) i, 0, w - 4.f, (float) getHeight()).toNearestInt(); }
    Rectangle<int> bar (int i, int k) const { auto c = cell (i).withTrimmedTop (43); const int w = c.getWidth() / 2 - 1; return k ? c.removeFromRight (w) : c.removeFromLeft (w); }
    SilenceProcessor& proc; int play = -1, len = 16, drag = -1, part = 0; uint32_t sum = 0; bool paintOn = true;
};

// ---- meters ----------------------------------------------------------------------------------------------------------
class MeterView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MeterView (Meters& m) : meters (m) { setTooltip ("Levels, peak and stereo correlation (left: out of phase, right: mono). Click to reset peak and clip."); setTitle ("Input and output meters"); }
    void mouseDown (const juce::MouseEvent&) override { meters.peak = 0; meters.clipped = false; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto y = [] (float x) { return juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (x, -60.f) + 60.f) / 60.f); };
        auto r = getLocalBounds(); auto foot = r.removeFromBottom (34); auto labels = r.removeFromBottom (16); const float h = (float) r.getHeight();
        const float v[4] = { meters.in[0], meters.in[1], meters.out[0], meters.out[1] }; const float xs[4] = { 0, 13, 40, 53 };
        for (int i = 0; i < 4; ++i)
        {
            const Rectangle<float> b (xs[i] + 2.f, 0, 11.f, h); g.setColour (theme::black.withAlpha (0.85f)); g.fillRoundedRectangle (b, 2.f);
            const float f = y (v[i]) * (h - 2); g.setGradientFill (juce::ColourGradient (theme::light, 0, 1, theme::teal, 0, h, false)); g.fillRect (b.reduced (1.5f, 1).withTop (h - 1 - f));
            g.setColour (theme::black); for (float q = 5; q < h; q += 5) g.fillRect (b.getX(), q, 11.f, 1.f);
        }
        g.setFont (theme::font (12.f)); g.setColour (theme::muted);
        g.drawText ("In", 2, labels.getY(), 24, 16, juce::Justification::centred); g.drawText ("Out", 42, labels.getY(), 24, 16, juce::Justification::centred);
        for (int d : { 0, -12, -24, -48 }) g.drawText (juce::String (d), 70, juce::jlimit (0, (int) h - 12, (int) (h * (float) -d / 60.f) - 6), 24, 12, juce::Justification::centredLeft);
        const bool clip = meters.clipped; const float pk = meters.peak; g.setColour (clip ? theme::warm : theme::light);
        g.drawText ((clip ? "Clip " : "Peak ") + (pk > 0.00001f ? juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dB" : juce::String ("--")), foot.removeFromTop (16), juce::Justification::centredLeft);
        const auto c = foot.toFloat().withTrimmedTop (6).withHeight (6); g.setColour (theme::black.withAlpha (0.85f)); g.fillRoundedRectangle (c, 3.f);
        const float cx = c.getX() + 4 + (c.getWidth() - 8) * (0.5f + 0.5f * meters.correlation); g.setColour (theme::mist); g.fillRect (c.getCentreX() - 0.5f, c.getY() - 2, 1.f, 10.f);
        g.setColour (meters.correlation < 0 ? theme::warm : theme::light); g.fillEllipse (cx - 4, c.getCentreY() - 4, 8, 8);
    }
private:
    Meters& meters;
};

// ---- the panel -------------------------------------------------------------------------------------------------------
class Panel final : public juce::Component, private juce::Timer
{
    struct Section { Rectangle<int> r; juce::String name; int onParam; };
public:
    Panel (SilenceProcessor& p, SilenceEditor& e) : proc (p), editor (e), steps (p), meters (p.core.meters)
    {
        setSize (theme::baseW, theme::baseH); setOpaque (true); buildHeader(); buildEngines(); buildMiddle(); buildBottom(); updateName(); startTimerHz (30);
    }
    void paint (juce::Graphics& g) override
    {
        const float s = juce::jlimit (0.5f, 3.f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (background.isNull() || std::abs (s - bgScale) > 0.01f) { bgScale = s; background = theme::makeBackground (s); }
        g.setOpacity (1.f); g.drawImage (background, getLocalBounds().toFloat());
        for (auto& q : sections)
        {
            const auto r = q.r.toFloat(); g.setColour (theme::black.withAlpha (0.50f)); g.fillRoundedRectangle (r, 5.f);
            g.setColour (theme::black.withAlpha (0.8f)); g.drawRoundedRectangle (r, 5.f, 1.f);
            g.setColour (theme::light.withAlpha (0.13f)); g.drawHorizontalLine (q.r.getBottom(), r.getX() + 5, r.getRight() - 5);
            if (q.name.isEmpty()) continue;
            const bool on = q.onParam < 0 || proc.param (q.onParam).getValue() > 0.5f;
            g.setColour (on ? theme::text : theme::muted); g.setFont (theme::font (17.f, true)); g.drawText (q.name, q.r.getX() + 12, q.r.getY() + 6, 200, 20, juce::Justification::centredLeft);
        }
        g.setColour (theme::text); g.setFont (theme::font (25.f, true)); g.drawText ("XAHAX", 64, 36, 90, 50, juce::Justification::centredLeft);
        g.setColour (theme::light); g.setFont (theme::font (25.f)); g.drawText ("SILENCE", 141, 36, 110, 50, juce::Justification::centredLeft);
        g.setFont (theme::font (13.f)); g.setColour (theme::text); g.drawText ("Time level", timeBar.withWidth (62), juce::Justification::centredLeft);
        const auto tb = timeBar.toFloat().withTrimmedLeft (64).withSizeKeepingCentre ((float) timeBar.getWidth() - 64, 6); g.setColour (theme::black); g.fillRoundedRectangle (tb, 3.f);
        g.setColour (theme::warm); if (timeLevel > 0.01f) g.fillRoundedRectangle (tb.withWidth (std::max (6.f, tb.getWidth() * timeLevel)), 3.f);
    }

private:
    template <class T, class... A> T* own (Rectangle<int> r, A&&... a) { auto* c = new T (std::forward<A> (a)...); owned.add (c); addAndMakeVisible (c); c->setBounds (r); return c; }
    Knob* knob (int id, const juce::String& n, Rectangle<int> r) { auto* k = own<Knob> (r, proc, id, n); knobs.add (k); return k; }
    juce::TextButton* button (const juce::String& t, const juce::String& tip, Rectangle<int> r, std::function<void()> f) { auto* b = own<juce::TextButton> (r, t); b->setTooltip (tip); b->setTitle (tip); b->onClick = std::move (f); return b; }
    void row (std::initializer_list<std::pair<int, const char*>> list, Rectangle<int> r) { const float w = (float) r.getWidth() / (float) list.size(); int i = 0; for (auto& [id, n] : list) knob (id, n, Rectangle<float> ((float) r.getX() + w * (float) i++, (float) r.getY(), w, (float) r.getHeight()).toNearestInt()); }

    void buildHeader()
    {
        sections.push_back ({ { 52, 36, 1096, 50 }, {}, -1 }); const int y = 46, h = 30;
        button ("<", "Previous preset", { 262, y, 28, h }, [this] { proc.presets.step (-1); updateName(); });
        name = button ("Init", "Choose a preset", { 293, y, 262, h }, [this] { presetMenu(); });
        button (">", "Next preset", { 558, y, 28, h }, [this] { proc.presets.step (1); updateName(); });
        button ("Save", "Save to the User bank", { 592, y, 54, h }, [this] { if (proc.presets.currentIsUser()) report (proc.presets.save (proc.presets.currentName())); else askName ("Save preset", {}, [this] (auto n) { report (proc.presets.save (n)); }); });
        slotA = button ("A", "Sound A", { 662, y, 30, h }, [this] { proc.selectSlot (0); updateName(); }); slotB = button ("B", "Sound B", { 694, y, 30, h }, [this] { proc.selectSlot (1); updateName(); });
        button ("Copy", "Copy this sound to the other slot", { 726, y, 50, h }, [this] { proc.copyToOtherSlot(); });
        button ("Random", "Randomise everything that is not locked", { 794, y, 92, h }, [this] { proc.randomiseNow ((RandomMode) (int) proc.currentPatch().v[kRnMode]); });
        button ("Mutate", "New variation of this sound", { 890, y, 84, h }, [this] { proc.randomiseNow (RandomMode::Mutation); });
        button ("Settings", "Presets, files and zoom", { 1056, y, 80, h }, [this] { settingsMenu(); });
        zoomButton = button ("100 %", "Zoom", { 990, y, 62, h }, [this] { zoomMenu(); });
    }
    void lockButton (Group g, Rectangle<int> r)
    {
        uint64_t mask = 0;
        for (int i = 0; i < 64 && i < kNumParams; ++i)
            if (params()[(size_t) i].group == g && params()[(size_t) i].rnd) mask |= bit (i);
        auto* b = own<TargetTag> (r, proc.locks, mask, "Lock", theme::muted);
        b->setTooltip ("Lock the whole section against Random and Mutation"); locks.add (b);
    }
    void engineHead (Rectangle<int> r, Group g, int onP, int bypP)
    {
        const int y = r.getY() + 6; int x = r.getRight() - 10;
        const auto place = [&] (int w) { x -= w; const Rectangle<int> q (x, y, w, 20); x -= 4; return q; };
        button ("Roll", "Randomise only this section", place (38), [this, g] { proc.randomiseNow ((RandomMode) (int) proc.currentPatch().v[kRnMode], 1u << (int) g); });
        lockButton (g, place (38));
        if (bypP >= 0) { own<Toggle> (place (52), proc, bypP, "Bypass"); own<Toggle> (place (32), proc, onP, "On"); }
    }
    void buildEngines()
    {
        const auto col = [] (int i) { return Rectangle<int> (52 + i * 368, 94, 360, 290); };
        const auto top = [] (Rectangle<int> r) { return Rectangle<int> (r.getX() + 8, r.getY() + 34, 344, 120); };
        const auto low = [] (Rectangle<int> r) { return Rectangle<int> (r.getX() + 8, r.getY() + 162, 344, 120); };
        auto r = col (0); sections.push_back ({ r, "Space", kSpOn }); engineHead (r, Group::Space, kSpOn, kSpByp);
        row ({ { kSpDepth, "Depth" }, { kSpDecay, "Decay" }, { kSpDiff, "Diffusion" }, { kSpCollapse, "Collapse" } }, top (r));
        row ({ { kSpChar, "Reflection" }, { kSpMove, "Movement" }, { kSpMix, "Mix" } }, low (r));
        r = col (1); sections.push_back ({ r, "Spectral", kFxOn }); engineHead (r, Group::Spectral, kFxOn, kFxByp);
        row ({ { kFxBlur, "Blur" }, { kFxShift, "Shift" }, { kFxDissolve, "Dissolve" }, { kFxDensity, "Density" } }, top (r));
        row ({ { kFxDelay, "Spectral delay" }, { kFxFrzDecay, "Freeze decay" }, { kFxMix, "Mix" } }, low (r).withWidth (240));
        own<Toggle> (Rectangle<int> (r.getX() + 254, r.getY() + 166, 96, 34), proc, kFxFreeze, "Freeze"); own<Choice> (Rectangle<int> (r.getX() + 254, r.getY() + 207, 96, 26), proc, kFxFrzMode); caption ("FFT size", { r.getX() + 254, r.getY() + 237, 96, 15 }); own<Choice> (Rectangle<int> (r.getX() + 254, r.getY() + 253, 96, 26), proc, kFxFft);
        r = col (2); sections.push_back ({ r, "Fragments", kFrOn }); engineHead (r, Group::Fragments, kFrOn, kFrByp);
        row ({ { kFrSize, "Grain size" }, { kFrDensity, "Density" }, { kFrScatter, "Scatter" }, { kFrPitch, "Pitch" } }, top (r));
        row ({ { kFrReverse, "Reverse" }, { kFrFeedback, "Feedback" }, { kFrMix, "Mix" } }, low (r).withWidth (240));
        own<Toggle> (Rectangle<int> (r.getX() + 254, r.getY() + 166, 96, 50), proc, kFrFreeze, "Freeze buffer");
    }
    void buildMiddle()
    {
        const int y = 392, h = 182, ky = y + 32, kh = 112, by = y + h - 32;
        Rectangle<int> r (52, y, 264, h); sections.push_back ({ r, "Evolution", -1 }); engineHead (r, Group::Evolution, -1, -1);
        row ({ { kEvAmount, "Amount" }, { kEvSpeed, "Speed" }, { kEvRandom, "Randomness" } }, { r.getX() + 8, ky, 248, kh });
        own<Choice> (Rectangle<int> (62, by, 68, 24), proc, kEvDir); own<Toggle> (Rectangle<int> (134, by, 50, 24), proc, kEvSync, "Sync"); own<Toggle> (Rectangle<int> (188, by, 58, 24), proc, kEvFreeze, "Freeze"); own<Momentary> (Rectangle<int> (250, by, 56, 24), proc, kEvReset, "Reset");
        r = { 324, y, 336, h }; sections.push_back ({ r, "Time designer", -1 }); timeBar = { r.getRight() - 172, y + 8, 160, 18 };
        row ({ { kTdAttack, "Attack" }, { kTdHold, "Hold" }, { kTdDissolve, "Dissolution" }, { kTdRelease, "Release" }, { kTdAmount, "Amount" } }, { r.getX() + 6, ky, 324, kh - 14 });
        own<Choice> (Rectangle<int> (334, by, 112, 24), proc, kTdCurve); own<Toggle> (Rectangle<int> (450, by, 56, 24), proc, kTdLoop, "Loop"); own<Toggle> (Rectangle<int> (510, by, 56, 24), proc, kTdSync, "Sync"); own<Momentary> (Rectangle<int> (570, by, 80, 24), proc, kTdTrigger, "Trigger");
        r = { 668, y, 236, h }; sections.push_back ({ r, "Random", -1 });
        row ({ { kRnAmount, "Amount" }, { kRnMutate, "Mutation" }, { kRnSeed, "Seed" } }, { r.getX() + 6, ky, 224, kh - 14 });
        own<Choice> (Rectangle<int> (678, by, 106, 24), proc, kRnMode); own<Toggle> (Rectangle<int> (788, by, 44, 24), proc, kRnHold, "Hold"); own<Toggle> (Rectangle<int> (836, by, 60, 24), proc, kRnRouting, "Routing");
        r = { 912, y, 236, h }; sections.push_back ({ r, "Routing", -1 });
        row ({ { kRtBlend, "Parallel blend" }, { kRtFeedback, "Feedback" } }, { r.getX() + 96, ky, 136, kh }); lockButton (Group::Routing, { r.getRight() - 48, y + 6, 38, 20 });
        caption ("Mode", { 922, y + 34, 82, 15 }); own<Choice> (Rectangle<int> (922, y + 51, 82, 26), proc, kRtMode); caption ("Order", { 922, y + 132, 82, 15 }); own<Choice> (Rectangle<int> (922, by, 216, 24), proc, kRtOrder);
    }
    void buildBottom()
    {
        Rectangle<int> r (52, 582, 800, 232); sections.push_back ({ r, "Negative space", -1 }); engineHead (r, Group::Negative, -1, -1);
        row ({ { kNsAmount, "Amount" }, { kNsGap, "Gap length" }, { kNsDensity, "Density" }, { kNsProb, "Probability" }, { kNsFade, "Fade" }, { kNsRate, "Free rate" }, { kNsLen, "Length" } }, { r.getX() + 8, 612, 590, 112 });
        own<Toggle> (Rectangle<int> (662, 624, 84, 26), proc, kNsSync, "Tempo sync"); own<Choice> (Rectangle<int> (752, 624, 90, 26), proc, kNsDiv);
        const auto put = [this] (const Pattern& p) { for (int i = 0; i < 16; ++i) proc.setStep (i, p[(size_t) i]); steps.repaint(); };
        button ("Random pattern", "New step pattern", { 662, 656, 116, 26 }, [this, put] { put (randomPattern (++patternSeed * 7919u + (uint32_t) juce::Time::getMillisecondCounter())); });
        button ("Reset", "Clear all steps", { 784, 656, 58, 26 }, [put] { put (Pattern {}); });
        const auto turn = [this, put] (int d) { const auto p = proc.currentPatch(); put (rotatePattern (p.steps, d, (int) p.v[kNsLen])); };
        button ("< Rotate", "Rotate steps left", { 662, 688, 88, 26 }, [turn] { turn (-1); }); button ("Rotate >", "Rotate steps right", { 754, 688, 88, 26 }, [turn] { turn (1); });
        addAndMakeVisible (steps); steps.setBounds (64, 731, 778, 75);
        r = { 860, 582, 288, 232 }; sections.push_back ({ r, "Output", -1 }); addAndMakeVisible (meters); meters.setBounds (872, 614, 98, 192);
        row ({ { kOutInput, "Input" }, { kOutGain, "Output" }, { kOutMix, "Wet / dry" } }, { 974, 614, 172, 100 });
        caption ("Monitor", { 982, 728, 80, 15 }); own<Choice> (Rectangle<int> (982, 746, 154, 26), proc, kOutMonitor); own<Toggle> (Rectangle<int> (982, 778, 154, 26), proc, kOutProtect, "Clip protection");
    }
    void caption (const juce::String& t, Rectangle<int> r) { auto* l = own<juce::Label> (r, juce::String(), t); l->setFont (theme::font (13.f)); l->setColour (juce::Label::textColourId, theme::muted); l->setBorderSize ({}); l->setInterceptsMouseClicks (false, false); }

    // ---- presets and settings ----
    void updateName() { name->setButtonText (proc.presets.currentName()); slotA->setToggleState (proc.activeSlot() == 0, juce::dontSendNotification); slotB->setToggleState (proc.activeSlot() == 1, juce::dontSendNotification); }
    void report (bool ok) { updateName(); if (! ok) juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("XAHAX SILENCE").withMessage ("That file could not be read or written.").withButton ("OK").withAssociatedComponent (this), nullptr); }
    void askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
    {
        auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this); w->setLookAndFeel (&getLookAndFeel()); w->addTextEditor ("name", initial, "Name");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done, safe = juce::Component::SafePointer<Panel> (this)] (int r) { if (r == 1 && safe != nullptr) done (w->getTextEditorContents ("name")); }), true);
    }
    void presetMenu()
    {
        juce::PopupMenu m, sub; const auto cur = proc.presets.currentName(); m.addItem ("Init", true, cur == "Init", [this] { proc.presets.loadInit(); updateName(); }); m.addSeparator(); juce::String cat;
        for (int i = 0; i < kNumFactory; ++i)
        {
            if (cat != kFactory[i].category) { if (cat.isNotEmpty()) m.addSubMenu (cat, sub); sub.clear(); cat = kFactory[i].category; }
            sub.addItem (kFactory[i].name, true, cur == kFactory[i].name, [this, i] { proc.presets.loadFactory (i); updateName(); });
        }
        m.addSubMenu (cat, sub); m.addSeparator(); juce::PopupMenu user;
        for (auto& n : proc.presets.userPresets()) user.addItem (n, true, cur == n, [this, n] { report (proc.presets.loadUser (n)); });
        m.addSubMenu ("User", user, user.getNumItems() > 0); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name));
    }
    void settingsMenu()
    {
        juce::PopupMenu m; const bool u = proc.presets.currentIsUser(); const auto cur = proc.presets.currentName(); const auto ext = juce::String ("*") + PresetManager::extension;
        m.addItem ("Save as...", [this, cur] { askName ("Save preset as", cur, [this] (auto n) { report (proc.presets.save (n)); }); });
        m.addItem ("Rename...", u, false, [this, cur] { askName ("Rename preset", cur, [this, cur] (auto n) { report (proc.presets.rename (cur, n)); }); });
        m.addItem ("Move to trash", u, false, [this, cur] { juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete preset").withMessage ("Move \"" + cur + "\" to the trash?").withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this), [this, cur, safe = juce::Component::SafePointer<Panel> (this)] (int r) { if (safe != nullptr && r == 1) { report (proc.presets.remove (cur)); proc.presets.loadInit(); updateName(); } }); });
        m.addSeparator();
        m.addItem ("Import...", [this, ext] { chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File(), ext); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (proc.presets.importFile (c.getResult())); }); });
        m.addItem ("Export...", [this, ext, cur] { chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (cur + PresetManager::extension), ext); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (proc.presets.exportFile (c.getResult())); }); });
        m.addItem ("Show User folder", [] { PresetManager::userFolder().createDirectory(); PresetManager::userFolder().revealToUser(); });
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }
    void zoomMenu() { juce::PopupMenu m; for (int z : { 50, 75, 100, 125, 150 }) m.addItem (juce::String (z) + " %", true, juce::roundToInt (proc.editorZoom * 100.f) == z, [this, z] { editor.setZoom ((float) z / 100.f); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (zoomButton)); }

    void timerCallback() override
    {
        const auto on = [this] (int p) { return proc.param (p).getValue() > 0.5f; };
        const bool e[3] = { on (kSpOn) && ! on (kSpByp), on (kFxOn) && ! on (kFxByp), on (kFrOn) && ! on (kFrByp) };
        for (auto* k : knobs) { const auto g = params()[(size_t) k->index()].group; bool a = g == Group::Space ? e[0] : g == Group::Spectral ? e[1] : g == Group::Fragments ? e[2] : true;
            if (k->index() == kNsRate) a = ! on (kNsSync); if (k->index() == kRtBlend) a = proc.param (kRtMode).getValue() > 0.1f;
            k->refresh (a); }
        for (auto* l : locks) l->refresh();
        const int state = on (kSpOn) + 2 * on (kFxOn) + 4 * on (kFrOn); if (state != engineState) { engineState = state; repaint (52, 94, 1096, 32); }
        const float t = proc.core.time.level; if (std::abs (t - timeLevel) > 0.004f) { timeLevel = t; repaint (timeBar); }
        steps.refresh(); meters.repaint(); if (name->getButtonText() != proc.presets.currentName() || slotA->getToggleState() != (proc.activeSlot() == 0)) updateName();
        zoomButton->setButtonText (juce::String (juce::roundToInt (proc.editorZoom * 100.f)) + " %");
    }

    SilenceProcessor& proc; SilenceEditor& editor; std::vector<Section> sections; juce::Image background; float bgScale = 0, timeLevel = 0; Rectangle<int> timeBar; int engineState = -1; uint32_t patternSeed = 0;
    juce::OwnedArray<juce::Component> owned; juce::Array<Knob*> knobs; juce::Array<TargetTag*> locks; StepGrid steps; MeterView meters;
    juce::TextButton *name = nullptr, *slotA = nullptr, *slotB = nullptr, *zoomButton = nullptr; std::unique_ptr<juce::FileChooser> chooser;
};

SilenceEditor::SilenceEditor (SilenceProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look); panel = std::make_unique<Panel> (p, *this); addAndMakeVisible (*panel);
    const float z = p.editorZoom; setResizable (true, true); setResizeLimits (theme::baseW / 2, theme::baseH / 2, theme::baseW * 3 / 2, theme::baseH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) theme::baseW / theme::baseH); setZoom (z);
}
SilenceEditor::~SilenceEditor() { panel.reset(); setLookAndFeel (nullptr); }
void SilenceEditor::setZoom (float z) { setSize (juce::roundToInt (theme::baseW * z), juce::roundToInt (theme::baseH * z)); }
void SilenceEditor::resized() { if (panel == nullptr) return; const float z = (float) getWidth() / theme::baseW; proc.editorZoom = z; panel->setTransform (juce::AffineTransform::scale (z)); }
