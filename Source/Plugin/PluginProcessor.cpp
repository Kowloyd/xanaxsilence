#include "PluginProcessor.h"
#include "../GUI/Editor.h"

using namespace xahax;

static juce::String valueText (int p, float v)
{
    const auto& d = params()[(size_t) p]; const juce::String unit (d.unit);
    if (unit == "%")  return juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "Hz") return std::abs (v) < 0.05f ? "0 Hz" : juce::String (v, std::abs (v) < 10.f ? 2 : 0) + " Hz";
    if (unit == "s")  return v < 1.f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms" : juce::String (v, v < 10.f ? 2 : 1) + " s";
    if (unit == "ms") return juce::String (v, v < 10.f ? 1 : 0) + " ms";
    if (unit == "st" || unit == "dB") return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " " + unit;
    return juce::String (v, v < 10.f ? 1 : 0) + " " + unit;
}
static float textValue (int p, const juce::String& t)
{
    const juce::String unit (params()[(size_t) p].unit); const float v = t.replaceCharacter (',', '.').getFloatValue();
    if (unit == "%") return v * 0.01f;
    if (unit == "s" && t.containsIgnoreCase ("ms")) return v * 0.001f;
    return v;
}

juce::AudioProcessorValueTreeState::ParameterLayout SilenceProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int p = 0; p < kNumParams; ++p)
    {
        const auto& d = params()[(size_t) p]; const juce::ParameterID id (d.id, 1);
        if (d.kind == Kind::Bool)
            l.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
        else if (d.kind == Kind::Int)
            l.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def));
        else if (d.kind == Kind::Choice)
            l.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
        else
        {
                juce::NormalisableRange<float> r (d.min, d.max,
                    [p] (float, float, float n) { return fromNorm (p, n); },
                    [p] (float, float, float v) { return toNorm (p, v); },
                    [] (float lo, float hi, float v) { return juce::jlimit (lo, hi, v); });
                l.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction ([p] (float v, int) { return valueText (p, v); })
                                                         .withValueFromStringFunction ([p] (const juce::String& t) { return textValue (p, t); })));
        }
    }
    return l;
}

SilenceProcessor::SilenceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", layout()), presets (*this)
{
    for (int p = 0; p < kNumParams; ++p)
    {
        const char* id = params()[(size_t) p].id;
        raw[(size_t) p] = apvts.getRawParameterValue (id); handles[(size_t) p] = apvts.getParameter (id);
    }
    for (int i = 0; i < 16; ++i) setStep (i, {});
    slots[0] = slots[1] = reference = currentPatch();
    slotNames[0] = slotNames[1] = presets.currentName();
    startTimerHz (20);
}
SilenceProcessor::~SilenceProcessor() { stopTimer(); }

void SilenceProcessor::prepareToPlay (double sr, int block)
{
    core.prepare (sr);
    scratch.setSize (2, juce::jmax (32, block));
    setLatencySamples (SilenceCore::latencyFor (currentPatch().v));
}
bool SilenceProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (i == mono || i == stereo) && (o == mono || o == stereo) && ! (i == stereo && o == mono);
}
void SilenceProcessor::timerCallback()       // latency changes reach the host from the message thread
{
    const int l = SilenceCore::latencyFor (currentPatch().v);
    if (l != getLatencySamples()) setLatencySamples (l);
}

Step SilenceProcessor::getStep (int i) const noexcept
{
    const auto w = steps[(size_t) i].load (std::memory_order_relaxed);
    return { (w & 1u) != 0, (w & 2u) != 0, (float) ((w >> 8) & 255u) / 255.f, (float) ((w >> 16) & 255u) / 255.f };
}
void SilenceProcessor::setStep (int i, const Step& s) noexcept
{
    const auto q = [] (float x) { return (uint32_t) (clamp01 (x) * 255.f + 0.5f); };
    steps[(size_t) i].store ((s.on ? 1u : 0u) | (s.accent ? 2u : 0u) | (q (s.prob) << 8) | (q (s.gate) << 16), std::memory_order_relaxed);
}
Patch SilenceProcessor::currentPatch() const noexcept
{
    Patch p;
    for (int i = 0; i < kNumParams; ++i) p.v[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    for (int i = 0; i < 16; ++i) p.steps[(size_t) i] = getStep (i);
    p.evoTargets = evoTargets.load(); p.timeTargets = timeTargets.load(); p.locks = locks.load();
    return p;
}

void SilenceProcessor::run (juce::AudioBuffer<float>& b, bool bypassed) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    const int n = b.getNumSamples(), ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels();
    for (int c = juce::jmax (ins, outs); c < b.getNumChannels(); ++c) b.clear (c, 0, n);
    if (n == 0 || outs == 0 || scratch.getNumSamples() == 0) return;

    Transport t;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm()) t.bpm = juce::jlimit (20.0, 999.0, *bpm);
            if (const auto q = pos->getPpqPosition()) { t.ppq = *q; t.valid = true; }
            t.playing = pos->getIsPlaying();
        }
    Patch p = currentPatch();
    if (bypassed)       // aligned dry signal, so bypassing never shifts the track in time
    {
        p.v[kOutMonitor] = 1; p.v[kOutInput] = p.v[kOutGain] = 0; p.v[kOutProtect] = 0;
    }
    const double startPpq = t.ppq;
    for (int at = 0; at < n;)
    {
        const int m = juce::jmin (n - at, scratch.getNumSamples());
        auto* L = scratch.getWritePointer (0); auto* R = scratch.getWritePointer (1);
        juce::FloatVectorOperations::copy (L, b.getReadPointer (0, at), m);
        juce::FloatVectorOperations::copy (R, b.getReadPointer (ins > 1 ? 1 : 0, at), m);
        t.ppq = startPpq + at / getSampleRate() * t.bpm / 60.0;
        core.process (L, R, m, p, t);
        if (outs == 1)
        {
            auto* d = b.getWritePointer (0, at);
            for (int i = 0; i < m; ++i) d[i] = 0.5f * (L[i] + R[i]);
        }
        else { b.copyFrom (0, at, L, m); b.copyFrom (1, at, R, m); }
        at += m;
    }
}
void SilenceProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) { run (b, false); }
void SilenceProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) { run (b, true); }

void SilenceProcessor::applyPatch (const Patch& p, Scope scope)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        // Momentary triggers are never recalled. Presets also leave monitoring, safety, the randomiser and locks to the user.
        if (i == kEvReset || i == kTdTrigger) continue;
        if (scope == Scope::Preset && (i == kOutInput || i == kOutMix || i == kOutMonitor || i == kOutProtect
                                       || params()[(size_t) i].group == Group::Random)) continue;
        auto& h = param (i); const float n = h.convertTo0to1 (p.v[(size_t) i]);
        if (std::abs (n - h.getValue()) > 1.0e-7f) { h.beginChangeGesture(); h.setValueNotifyingHost (n); h.endChangeGesture(); }
    }
    for (int i = 0; i < 16; ++i) setStep (i, p.steps[(size_t) i]);
    evoTargets = p.evoTargets; timeTargets = p.timeTargets;
    if (scope == Scope::Everything) locks = p.locks; else core.rearm = true;
}

void SilenceProcessor::randomiseNow (RandomMode mode, uint32_t groups)
{
    Patch now = currentPatch();
    // Work from the sound the user last shaped or loaded, not from the previous roll, so a seed is repeatable.
    bool untouched = haveRandom;
    for (int i = 0; untouched && i < kNumParams; ++i)
        if (params()[(size_t) i].group != Group::Random && params()[(size_t) i].group != Group::Output)
            untouched = std::abs (toNorm (i, now.v[(size_t) i]) - toNorm (i, lastRandom.v[(size_t) i])) < 1.0e-3f;
    if (! untouched) reference = now;
    if (now.v[kRnHold] < 0.5f)
    {
        const auto next = (float) (hash32 ((uint32_t) now.v[kRnSeed], 4242u) % 10000u);
        param (kRnSeed).setValueNotifyingHost (param (kRnSeed).convertTo0to1 (next)); now.v[kRnSeed] = next;
    }
    Patch ref = reference; ref.locks = now.locks;
    for (int i = 0; i < kNumParams; ++i)
        if ((now.locks & bit (i)) != 0 || (groups & (1u << (int) params()[(size_t) i].group)) == 0
            || params()[(size_t) i].group == Group::Output || params()[(size_t) i].group == Group::Random)
            ref.v[(size_t) i] = now.v[(size_t) i];
    ref.steps = now.steps; ref.evoTargets = now.evoTargets; ref.timeTargets = now.timeTargets;
    const float amount = now.v[mode == RandomMode::Mutation ? kRnMutate : kRnAmount];
    applyPatch (randomise (ref, mode, amount, (uint32_t) now.v[kRnSeed] + 1u, now.v[kRnRouting] > 0.5f, groups), Scope::Everything);
    lastRandom = currentPatch(); haveRandom = true;
}

void SilenceProcessor::selectSlot (int s)
{
    if (s == slot) return;
    slots[slot] = currentPatch(); slotNames[slot] = presets.currentName(); slot = s;
    applyPatch (slots[s], Scope::Everything); presets.setCurrentName (slotNames[s]);
}
void SilenceProcessor::copyToOtherSlot() { slots[1 - slot] = currentPatch(); slotNames[1 - slot] = presets.currentName(); }

std::unique_ptr<juce::XmlElement> SilenceProcessor::patchToXml (const Patch& p)
{
    auto x = std::make_unique<juce::XmlElement> ("PATCH"); x->setAttribute ("version", 1);
    auto* v = x->createNewChildElement ("PARAMETERS");
    for (int i = 0; i < kNumParams; ++i) v->setAttribute (params()[(size_t) i].id, (double) p.v[(size_t) i]);
    for (auto& s : p.steps)
    {
        auto* e = x->createNewChildElement ("STEP"); e->setAttribute ("on", s.on); e->setAttribute ("accent", s.accent);
        e->setAttribute ("prob", (double) s.prob); e->setAttribute ("gate", (double) s.gate);
    }
    const auto ids = [] (uint64_t m) { juce::StringArray a; for (int i = 0; i < 64 && i < kNumParams; ++i) if (m & bit (i)) a.add (params()[(size_t) i].id); return a.joinIntoString (" "); };
    x->setAttribute ("evolution", ids (p.evoTargets)); x->setAttribute ("time", ids (p.timeTargets)); x->setAttribute ("locks", ids (p.locks));
    return x;
}
bool SilenceProcessor::patchFromXml (const juce::XmlElement& x, Patch& out)
{
    auto* v = x.getChildByName ("PARAMETERS"); if (! x.hasTagName ("PATCH") || v == nullptr) return false;
    Patch p;
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = params()[(size_t) i]; const double q = v->getDoubleAttribute (d.id, d.def);
        p.v[(size_t) i] = std::isfinite (q) ? juce::jlimit (d.min, d.max, (float) q) : d.def;
    }
    int i = 0;
    for (auto* e : x.getChildWithTagNameIterator ("STEP"))
        if (i < 16) p.steps[(size_t) i++] = { e->getBoolAttribute ("on"), e->getBoolAttribute ("accent"),
                                              clamp01 ((float) e->getDoubleAttribute ("prob", 1)), clamp01 ((float) e->getDoubleAttribute ("gate", 1)) };
    const auto mask = [&x] (const char* key, bool modOnly) { uint64_t m = 0; for (auto& t : juce::StringArray::fromTokens (x.getStringAttribute (key), " ", "")) { const int k = findParam (t.toRawUTF8()); if (k >= 0 && (! modOnly || params()[(size_t) k].mod)) m |= bit (k); } return m; };
    p.evoTargets = mask ("evolution", true); p.timeTargets = mask ("time", true); p.locks = mask ("locks", false);
    out = p; return true;
}
void SilenceProcessor::getStateInformation (juce::MemoryBlock& mb)
{
    juce::XmlElement root ("XAHAXSILENCE"); root.setAttribute ("slot", slot); root.setAttribute ("zoom", (double) editorZoom.load());
    for (int s = 0; s < 2; ++s)
    {
        auto x = patchToXml (s == slot ? currentPatch() : slots[s]);
        x->setAttribute ("name", s == slot ? presets.currentName() : slotNames[s]); root.addChildElement (x.release());
    }
    copyXmlToBinary (root, mb);
}
void SilenceProcessor::setStateInformation (const void* data, int size)
{
    const auto root = getXmlFromBinary (data, size); if (root == nullptr || ! root->hasTagName ("XAHAXSILENCE")) return;
    int s = 0;
    for (auto* x : root->getChildWithTagNameIterator ("PATCH"))
        if (s < 2) { patchFromXml (*x, slots[s]); slotNames[s] = x->getStringAttribute ("name", "Init"); ++s; }
    slot = juce::jlimit (0, 1, root->getIntAttribute ("slot")); editorZoom = (float) juce::jlimit (0.5, 1.5, root->getDoubleAttribute ("zoom", 1.0));
    applyPatch (slots[slot], Scope::Everything); presets.setCurrentName (slotNames[slot]); haveRandom = false;
}

juce::AudioProcessorEditor* SilenceProcessor::createEditor() { return new SilenceEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SilenceProcessor(); }
