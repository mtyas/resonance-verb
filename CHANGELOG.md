# Changelog

## Unreleased

- Preset browser: the presets you used last, Random, a count for every group, and a click (or the arrow keys) loads.
  ◀ / ▶ stay within the group chosen in the browser. A renamed preset keeps its star.
- Fixed: *Decay by register* drew its points but not its curve.

## 0.10.0

- **New window**: resizable, with pictures you can drag for the blur, the tone and the compressor, level meters, help for
  every control, fine turning with Shift, a right-click menu on every knob, and controls dimmed while they do nothing.
- **Follow**: recognises the chord (or the notes) in the input or the sidechain and opens the matching strings
  between Low and High. Follow Time sets how long a change must last.
- Scala scales (`.scl`), keyboard maps (`.kbm`), built-in scales and MTS-ESP, saved with the session.
- **String sets**: grand piano, harp, sitar strings, dulcimer, vibraphone and chime bars.
- **Prepared**: rubber, bolts and screws between the strings, in a different place on every note.
- **E-Bow**: keeps every open string sounding once the input has set it going.
- Sessions from older versions get defaults for parameters they don't contain.
- New factory presets: *Follow the Chords*, *Sitar Strings (D)*, *Bowed Strings (A Minor)*, *Prepared Piano (Chromatic)*,
  *Vibraphone Bars (F Major 7)*.

## 0.9.0 (first public release)

### Engine
- Sympathetic string matrix: 64 voices × 48 modal lanes, 1–3 detuned unisons, stiff-string inharmonicity,
  frequency-dependent loss, SSE2/NEON vectorised, zero latency.
- Double decay (Weinreich), feed-forward Halo bridge coupling (unconditionally stable), soundboard Body and Bleed.
- Continuous half-pedal (CC64 and an automatable Pedal control), Freeze, pitch bend.
- Blur: modulated Thiran-allpass diffusion with an FDN tail.
- Input HP/LP, drive, sidechain excitation source, pre-delay; wet low cut and tilt, compressor, ducking, width.
- Tuning: A4 reference, five temperaments, octave stretch.

### Playing
- Strings modes: MIDI, MIDI Latch, Scale (22 scales and chords); on-screen 88-key keyboard showing live string energy.

### Workflow
- Undo / redo (gestures and preset loads; automation and MIDI CCs are not recorded).
- Preset browser: 17 factory presets, user presets (`.rvpreset`), categories, search, favourites, sorting,
  Save As / Rename / Delete (to Trash) / Import / Show Folder, modified indicator, host programs.
- MIDI learn on every control, mappings saved per session, plus a default mapping.

### Formats
- VST3, AU (macOS), CLAP, LV2 (Linux), Standalone; macOS universal binaries.
