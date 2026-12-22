# DSP reference

Modulation is evaluated every 32 samples in normalised units, clamped to each parameter's range and smoothed (20 ms).
Changes to engine on/off, order, routing mode or FFT size happen at the bottom of an 8 ms fade.

## Space
Eight early taps per channel, morphing between an orderly room and an irregular cluster (Reflection) -> four all-pass
diffusers (Diffusion) -> 8-line feedback delay network with a lossless Householder matrix (Decay sets RT60).
Movement modulates the line lengths, tilts left/right gain and rotates the image using smooth non-repeating noise.
Collapse does three things: shortens decay, ducks the tail when the source stops, and removes the side signal.
Limitation: this is a creative processor. Reverb already recorded in the input is not removed.

## Spectral
STFT, sqrt-Hann analysis and synthesis windows, 75 % overlap. With neutral settings it reconstructs the input exactly.

| FFT | Latency at 48 kHz | Bin width | Character |
|---|---|---|---|
| 512 | 10.7 ms | 93.8 Hz | tight transients, coarse pitch |
| 1024 | 21.3 ms | 46.9 Hz | |
| 2048 | 42.7 ms | 23.4 Hz | default |
| 4096 | 85.3 ms | 11.7 Hz | |
| 8192 | 170.7 ms | 5.9 Hz | fine pitch, smeared transients |

- Freeze: stores magnitude and per-bin phase advance, then resynthesises. Capture & Decay adds a different decay time per bin.
- Blur: magnitudes are averaged over time and neighbouring bins while phases are randomised.
- Shift: bins move by whole steps; the exact shift is carried in frame-to-frame phase. Small shifts add slight amplitude modulation.
- Density: keeps bins that stand above their local average. Dissolve: bins fade out individually, quieter ones first.
- Spectral delay: history ring up to 1.5 s, with a different delay for about three bands per octave.
Limitation: strong Blur and Freeze soften transients; that is inherent to STFT processing.

## Fragments
64 pre-allocated voices, Hann envelopes, 4-point Hermite interpolation. Two band-limited buffer copies prevent aliasing when
pitching up. Start positions are chosen so a grain can never cross the write head. Scatter spreads time, position, size, level
and pan; at zero the grain clock is an exact rhythm. Density is limited to what 64 voices can carry at the chosen grain size.

## Feedback safety
Both loops (grain feedback, 180 ms chain feedback) are band-limited or DC-blocked, softly bounded, and governed: the returned
level may not exceed a ceiling that follows the loop input and then falls 60 dB in 3 to 30 s. Self-oscillation without input is
therefore not possible. With a frozen source, chain feedback also fades.

## Evolution
Offset per parameter, a pure function of seed and phase. Randomness goes from a sine cycle, through non-repeating noise, to a slow
drift. Direction limits movement to below, around or above the set value. Sync uses power-of-two multiples of one cycle per bar.

## Time Designer
Attack 0 to 1, Hold, Dissolution 1 to 0.35, Release to 0. Sync rounds each stage to sixteenths and starts with the transport.

## Negative Space
An active step opens a gap. Depth = Amount (80 % of it without accent). Density thins the pattern, always the same steps;
Probability is re-rolled on every pass. Follows host position when synced.

## Routing
Serial A > B > C. Parallel: blend 0 = first engine only, 1 = all equal. Hybrid: A > (B + C), blend balances B and C.
All parallel and dry paths are delayed to match Spectral.

## Output
Protection is a zero-latency soft ceiling, transparent below -1.9 dBFS. It is not a limiter and can be switched off.

## Additions to the specification
Freeze decay (needed by Capture & Decay), step division and free step rate (needed by Tempo Sync / Free Time), Hold Seed, Time amount.
