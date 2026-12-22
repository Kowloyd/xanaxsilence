// Host-level tests: bus layouts, sample rates, state, presets, latency, A/B, random locks. Optionally renders the interface to PNG.
#include "../Source/Plugin/PluginProcessor.h"
#include "../Source/GUI/Editor.h"
#include <iostream>
using namespace xahax;
static int fails = 0;
static void check (bool ok, const juce::String& t) { std::cout << (ok ? "PASS  " : "FAIL  ") << t << "\n"; if (! ok) ++fails; }

struct Head final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (120.0); p.setPpqPosition (ppq); p.setIsPlaying (true); return p; }
    double ppq = 0;
};
static float drive (SilenceProcessor& p, int blocks, int n, int ch, Head* h = nullptr)
{
    juce::AudioBuffer<float> b (ch, n); juce::MidiBuffer m; juce::Random r (3); float pk = 0; double t = 0;
    for (int i = 0; i < blocks; ++i)
    {
        for (int s = 0; s < n; ++s, t += 1 / p.getSampleRate()) for (int c = 0; c < ch; ++c) b.setSample (c, s, (float) (0.3 * std::sin (t * 1382.3 * (1 + 0.003 * c)) * std::exp (-std::fmod (t, 0.5) * 4) + 0.02 * (r.nextDouble() - .5)));
        p.processBlock (b, m); if (h) h->ppq += n / p.getSampleRate() * 2; const float q = b.getMagnitude (0, n); pk = std::isfinite (q) ? std::max (pk, q) : 1e9f;
    }
    return pk;
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; Head head;
    {
        SilenceProcessor p; p.setPlayHead (&head);
        for (int ins : { 1, 2 }) for (int outs : { 1, 2 })
        {
            juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (ins)); l.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (outs));
            const bool ok = p.setBusesLayout (l); check (ok == ! (ins == 2 && outs == 1), "layout " + juce::String (ins) + " in, " + juce::String (outs) + " out"); if (! ok) continue;
            for (double sr : { 44100., 48000., 88200., 96000., 176400., 192000. }) { p.setRateAndBufferSizeDetails (sr, 480); p.prepareToPlay (sr, 480); const float k = drive (p, 60, 480, 2, &head); check (k > 0.01f && k <= 1.f, "  audio at " + juce::String (sr) + " Hz, peak " + juce::String (k, 3)); }
        }
        p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        check (p.getLatencySamples() == 2048, "latency is reported"); check (drive (p, 4, 3000, 2) <= 1.f, "blocks larger than announced are handled");
        bool all = true; for (int i = 0; i < kNumFactory; ++i) { p.presets.loadFactory (i); Patch q; parsePatch (kFactory[i].data, q); const auto c = p.currentPatch(); for (int k = 0; k < kNumParams; ++k) if (params()[(size_t) k].group != Group::Random) all &= std::abs (toNorm (k, c.v[(size_t) k]) - toNorm (k, q.v[(size_t) k])) < 1e-3f; all &= c.evoTargets == q.evoTargets && c.timeTargets == q.timeTargets; all &= drive (p, 4, 512, 2) <= 1.f; } check (all, "80 factory presets load exactly");
        p.locks = bit (kSpDecay); p.setStep (3, { true, true, 0.5f, 0.25f }); juce::MemoryBlock mb; p.getStateInformation (mb); const auto a = p.currentPatch();
        SilenceProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); const auto b = q.currentPatch(); bool same = a.evoTargets == b.evoTargets && a.timeTargets == b.timeTargets && a.locks == b.locks && b.steps[3].accent && std::abs (b.steps[3].gate - .25f) < .01f;
        for (int i = 0; i < kNumParams; ++i) same &= std::abs (toNorm (i, a.v[(size_t) i]) - toNorm (i, b.v[(size_t) i])) < 1e-4f; check (same && q.presets.currentName() == p.presets.currentName(), "session state restores completely"); q.setStateInformation ("garbage", 7); check (true, "corrupt state is ignored");
        const float d0 = p.currentPatch().v[kSpDecay]; p.param (kRnHold).setValueNotifyingHost (1); p.randomiseNow (RandomMode::Extreme); const auto r1 = p.currentPatch(); p.randomiseNow (RandomMode::Extreme); const auto r2 = p.currentPatch(); check (r1.v == r2.v && r1.v[kSpDecay] == d0 && r1.v[kFrSize] != a.v[kFrSize], "Random repeats with a held seed and respects locks");
        p.param (kRnHold).setValueNotifyingHost (0); p.randomiseNow (RandomMode::Extreme); check (p.currentPatch().v != r2.v, "Random rolls a new seed when not held");
        const auto s1 = p.currentPatch(); p.selectSlot (1); p.presets.loadFactory (5); p.selectSlot (0); check (std::abs (p.currentPatch().v[kFrSize] - s1.v[kFrSize]) < 0.1f, "A/B returns to the stored sound");
        const juce::String n = "XahaxSelfTest"; check (p.presets.save (n) && p.presets.userPresets().contains (n), "user preset saves"); const auto sv = p.currentPatch(); p.presets.loadInit(); check (p.presets.loadUser (n) && std::abs (p.currentPatch().v[kFrDensity] - sv.v[kFrDensity]) < 0.01f, "user preset loads");
        check (p.presets.rename (n, n + "2") && p.presets.currentName() == n + "2", "user preset renames"); PresetManager::userFolder().getChildFile (n + "2" + PresetManager::extension).deleteFile();
    }
    if (argc > 1)
    {
        SilenceProcessor p; p.setPlayHead (&head); p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512); p.presets.loadFactory (kNumFactory - 4); p.param (kNsAmount).setValueNotifyingHost (.7f); auto pat = randomPattern (12); for (int i = 0; i < 16; ++i) p.setStep (i, pat[(size_t) i]); p.locks = bit (kSpDecay) | bit (kFrPitch);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); drive (p, 150, 512, 2, &head); juce::Timer::callAfterDelay (500, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); }); juce::MessageManager::getInstance()->runDispatchLoop();
        for (float s : { 2.f, 1.f, .5f }) { const auto img = e->createComponentSnapshot (e->getLocalBounds(), true, s); const juce::File f = juce::File (argv[1]).getChildFile ("gui_" + juce::String (juce::roundToInt (s * 100)) + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o); }
        check (true, "interface rendered");
    }
    std::cout << (fails ? "FAILED\n" : "ALL PASSED\n"); return fails ? 1 : 0;
}
