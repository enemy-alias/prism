# PRISM

A polyphonic synthesiser and sound-design instrument for macOS (Audio Unit).

## Install

```
curl -fsSL https://raw.githubusercontent.com/enemy-alias/prism/main/install.sh | bash
```

## Signal path

Each key plays a chord of up to 6 notes. Each chord note has its own voice:

1. Five layers (Synth, Pluck, Bass, Vocal, Bells) with 16 built-in sounds each, or a user sample.
2. A granular engine that cuts grains from sample A or B. Grain Morph sets the odds of B.
3. A resonator with 16 partials. The pad blends 4 of 48 materials. The layers can feed it.
4. A filter with 10 types.

All voices pass through 8 reorderable effects: equaliser, glitch, crusher, shimmer reverb, multiband OTT, spectral delay, saturation, chorus. The changes in version 1.1 are listed in [CHANGES-1.1.md](CHANGES-1.1.md).

## Controls

| Control | Action |
|---|---|
| Chords, Notes | Chords: one key plays a chord. Notes: one key plays one note, with every layer; the lowest held key carries the Bass layer. Presets and Dice keep the mode. |
| Pad | Drag for X and Y. Scroll or Shift-drag for Overtones. Click a corner name to change its material. |
| Dice | Rerolls every unlocked module. A module's own die rerolls that module only. User samples are never replaced. |
| Deviance | 0% gives micro-variations. 100% allows any value, key, scale, and chord. |
| Look for | Steers Dice towards a kind of sound. |
| Lock | Holds a module's values while Dice runs. Alt-click leaves only that module open. |
| A, B, C, D | Click an empty key to store the sound, or a stored key to recall it. Right-click to replace or clear. Settings holds the glide time. |
| Capture | Turns what PRISM just played into grain sample A or B. |
| Modulation source | Drag onto a knob, slider, waveform, or the pad. Set the amount under Routes. Scale by adds a second source that controls the amount. |
| LFO and step displays | Draw in them. |
| Any knob | Shift-drag for fine control. Double-click to reset. Right-click to type a value or edit routes. |
| Progression | Click to hear a chord. Drag up or down to change it. Right-click for its length. |
| Drag progression, Drag last played | Drag to a track to export MIDI. |

## Build

`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`

Tests: `ctest --test-dir build`. JUCE 8.0.10 is fetched automatically. The typeface is Coda (SIL Open Font Licence).
