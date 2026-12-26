# PRISM

A polyphonic synthesiser and sound-design instrument for macOS (Audio Unit).

## Install

```
curl -fsSL https://raw.githubusercontent.com/enemy-alias/prism/main/install.sh | bash
```

## Signal path

Each key plays a chord of up to 6 notes. Each chord note has its own voice:

1. Five layers (Synth, Pluck, Bass, Vocal, Bells) with 8 built-in sounds each, or a user sample.
2. A granular engine that cuts grains from sample A or B. Grain Morph sets the odds of B.
3. A resonator with 16 partials. The pad blends 4 of 48 materials. The layers can feed it.

All voices pass through 5 reorderable effects: shimmer reverb, multiband OTT, spectral delay, saturation, chorus.

## Controls

| Control | Action |
|---|---|
| Chords, Notes | Chords: one key plays a chord. Notes: one key plays one note, with every layer; the lowest held key carries the Bass layer. Presets and Dice keep the mode. |
| Pad | Drag for X and Y. Scroll or Shift-drag for Overtones. Click a corner name to change its material. |
| Dice | Rerolls every unlocked module. A module's own die rerolls that module only. User samples are never replaced. |
| Deviance | 0% gives micro-variations. 100% allows any value, key, scale, and chord. |
| Lock | Holds a module's values while Dice runs. |
| Modulation source | Drag onto a knob, slider, waveform, or the pad. Set the amount under Routes. |
| Any knob | Shift-drag for fine control. Double-click to reset. Right-click to type a value or edit routes. |
| Progression | Click to hear a chord. Drag up or down to change it. Right-click for its length. |
| Drag progression, Drag last played | Drag to a track to export MIDI. |

## Build

`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`

Tests: `ctest --test-dir build`. JUCE 8.0.10 is fetched automatically. The typeface is Geologica (SIL Open Font Licence).
