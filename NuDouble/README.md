# NuDouble v1.0.0

Vocal doubler by NuWorld Inc ("NuDouble by Nu Legacy"). Working name —
pending Evelyn's clearance, internal use only.

Takes one vocal take and makes it feel like a believable double:
pitch-shifted, timing-offset copies of the voice blended beside the
original and spread in stereo — the thick doubled sound used on hooks
and adlibs. It is NOT a chorus: the copies use fixed detune and fixed
delay, with no LFO modulation anywhere in the engine.

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| amount | Amount | 0 … 100 % | 65 % |
| detune | Detune | 0 … 25 cents | +8 cents |
| timing | Timing | 0 … 40 ms | 18 ms |
| width | Width | 0 … 100 (Narrow / Medium / Wide) | 100 (Wide) |
| output | Output | −12 … +12 dB | 0.0 dB |
| mode | Mode | One Double / Two Doubles | Two Doubles |
| doubleOn | Double On | on/off | on |
| bypass | Bypass | on/off | off |

## Engine design (choices where the face spec was silent)

- **Detune scheme — symmetric.** TWO DOUBLES: copy A is pitch-shifted
  +DETUNE cents, copy B −DETUNE cents. ONE DOUBLE: the single copy is
  +DETUNE cents. Pitch shifting is a real two-tap Hann-crossfaded
  delay-line shifter (window W ≈ 21.33 ms); the copies' pitch genuinely
  moves by the stated cents (bench check 3 measures it by FFT).
- **Timing.** Both copies sit exactly TIMING ms behind the dry voice:
  their pitch-tap mean delay equals the dry delay (W/2), and TIMING is
  added on top. Decorrelation between the two copies comes from the
  opposite detune, not from hidden extra delays.
- **Width.** Equal-power pan. TWO DOUBLES pans copy A to −WIDTH and
  copy B to +WIDTH; ONE DOUBLE pans its single copy to +WIDTH (right).
  WIDTH 0 collapses both copies to centre.
- **Amount.** Dry gain is always 1.0; each copy's gain is AMOUNT/100,
  scaled by 1/√(number of copies) so ONE and TWO DOUBLES sit at a
  comparable blend level.
- **Latency — stated honestly.** The dry voice is deliberately delayed
  by W/2 samples so it aligns with the copies' mean tap delay:
  **512 samples @ 48 kHz (≈ 10.7 ms)**, reported via
  `getLatencySamples()` and measured by bench check 2. TIMING comes on
  top of that for the copies only.
- **Narrow-width phase behaviour — measured, not hidden.** At WIDTH 0
  the copies sum in mono against the dry voice; with TIMING > 0 that is
  a textbook comb filter. Bench check 6b measures a notch at 527.8 Hz
  vs the 500 Hz peak at TIMING 18 ms. This is the honest physics of a
  centre-collapsed delayed double; WIDTH is the cure, and the copies'
  detune softens it in real use (the bench isolates it with DETUNE 0).
- Bypass is bit-exact. DOUBLE ON off = the plain (latency-delayed) dry
  voice, no copies.

## Build

JUCE 8.0.4 (shared dev-tree checkout), VST3 + Standalone, company
"NuWorld Inc", plugin code `NuDb`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

## Harnesses (Tests/)

- `NuDoubleTest` — Duke's bench (bypass bit-exact, latency, detune FFT
  at 25 and 8 cents, timing impulses at 10/30 ms, amount blend, width
  side/mid + narrow-width comb, one vs two doubles, double-off unity,
  output trim, soak).
- `NuDoubleShot <outDir>` — editor screenshots (live.png /
  bypassed.png / one-double.png) from the real built editor.
- `NuDoubleRender <in.wav> <outDir>` — raw vs doubled A/B renders at
  the face defaults, level-matched, delta printed.
