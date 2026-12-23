# Test status

Verified on Linux x86-64 (GCC 13), JUCE 8.0.4:
- VST3 and Standalone compile; the VST3 loads, processes 10 s with random automation, restores state and opens its editor in JUCE's plugin host.
- Mono/mono, mono/stereo, stereo/stereo at 44.1 to 192 kHz; block sizes 1 to 1031.
- Spectral reconstruction error below -130 dB at the reported latency, for all five FFT sizes.
- No heap allocation while processing, including structural switches.
- Maximum feedback for 30 s, then 30 s without input: bounded and decaying, with protection off.
- All 80 presets: finite, usable level, silent for silent input, mutually different by measurement.
- Endurance: 6 demanding presets, 45 simulated minutes each: no faults, no heap use, level drift under 0.7 dB. (CI runs 2 minutes each and checks for runaway level only.)
- Preset loudness levelled on three synthetic musical sources: 74 of 80 within -6 to +2 dB of the input, the rest deliberately sparse.
- Heaviest preset measured about 4 % of one core at 48 kHz on the build machine.

Verified on Windows x64 (GitHub Actions, MSVC): VST3 and Standalone compile; all four test programs pass, including loading
the finished VST3 in JUCE's plugin host.

Not verified yet:
- macOS builds, and therefore AU.
- The Windows installer has been built but not yet run on a user's PC.
- Logic Pro and REAPER, on any system; no host transport other than a simulated one.
- The Standalone app was compiled without ALSA here, so its audio device handling is untested.
- Presets were measured with a synthetic test signal, not judged by ear on real recordings.
