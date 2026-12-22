// Scans, loads and runs the built VST3 through JUCE's plugin host, including its editor and saved state.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    juce::ScopedJuceInitialiser_GUI gui; juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, argv[1]);
    if (found.isEmpty()) { std::cout << "FAIL  no plugin found\n"; return 1; }
    juce::String error; auto p = format.createInstanceFromDescription (*found[0], 48000, 256, error);
    if (p == nullptr) { std::cout << "FAIL  " << error << "\n"; return 1; }
    std::cout << "PASS  loaded " << p->getName() << ", " << p->getParameters().size() << " parameters\n";
    p->prepareToPlay (48000, 256); juce::AudioBuffer<float> b (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 256); juce::MidiBuffer m; juce::Random r; float peak = 0; bool bad = false;
    for (int i = 0; i < 2000; ++i)
    {
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 256; ++s) b.setSample (c, s, 0.3f * std::sin ((float) (i * 256 + s) * 0.03f));
        if (i % 25 == 0) { auto& ps = p->getParameters(); ps[r.nextInt (ps.size())]->setValue (r.nextFloat()); }      // automation torture
        p->processBlock (b, m); const float q = b.getMagnitude (0, 256); bad |= ! std::isfinite (q); peak = juce::jmax (peak, q);
    }
    std::cout << (bad || peak < 1e-4f ? "FAIL" : "PASS") << "  10 s of audio with random automation, peak " << peak << ", latency " << p->getLatencySamples() << "\n";
    juce::MemoryBlock state; p->getStateInformation (state); p->setStateInformation (state.getData(), (int) state.getSize());
    { std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor()); std::cout << (e ? "PASS" : "FAIL") << "  editor opens at " << (e ? e->getWidth() : 0) << " x " << (e ? e->getHeight() : 0) << "\n"; if (! e) bad = true; }
    p->releaseResources(); return bad || peak < 1e-4f ? 1 : 0;
}
