# VibeVolt Preset File Format (`.vgpreset`)

All factory and user presets in **VibeVolt** share a portable, human-readable **`.vgpreset`** JSON file format stored on disk under `presets/<instrumentId>/<filename>.vgpreset` (and automatically in `<Documents>/VibeVolt/presets/<instrumentId>/` inside the native VST3 plugin).

## Directory Structure (`presets/` & `Documents/VibeVolt/presets/`)

```text
Documents/VibeVolt/presets/
├── modelv/
│   ├── 01_lucky_lead_evp.vgpreset
│   ├── 02_funky_rubber_bass.vgpreset
│   └── ...
├── vp8000/
├── mvs20/
├── profit5/
├── vuno106/
├── ovxa/
├── shlol/
├── xd7/
├── carp2600/
├── xpanda/
├── d808/
├── d909/
├── leandrum/
└── vdsv/
```

Run `node --experimental-strip-types scripts/sync-presets.mjs` to regenerate all 239 factory `.vgpreset` files cleanly from `src/state/presets.ts`.

## File Schema (`VoltPresetFile`)

```json
{
  "format": "vibevolt-preset",
  "version": 1,
  "instrument": "vp8000",
  "name": "Trance HyperSaw Anthem",
  "category": "Lead",
  "author": "Factory",
  "filename": "01_trance_hypersaw_anthem.vgpreset",
  "params": {
    "revision": "vp8000_1997",
    "osc1Wave": "hypersaw",
    "osc1Ctrl1": 0.62,
    "osc1Ctrl2": 0.72,
    "cutoff": 0.68,
    "resonance": 0.24
  },
  "channelFx": { ... },
  "masterLevel": 1.0
}
```

*(Legacy v26–v32 `.vgpreset` files and `"volt-and-grit-preset"` headers remain 100% readable via `vst3/src/dsp/LegacyAliases.h`.)*

## Saving & Loading Custom Presets

- **Preset Browser:** Groups all presets by category (`Bass`, `Lead`, `Pad`, `Brass & Poly`, `Keys & Bells`, `Arp & Seq`, `SFX & Perc`, `Drum Kits`) plus a dedicated `USER (.vgpreset)` section showing each entry's `.vgpreset` filename.
- **Save:** Snapshots the full instrument state — including `revision`, panel parameters, sequencer patterns, patchbay cables, custom drum pads, per-channel FX, and `masterLevel` — directly into `<Documents>/VibeVolt/presets/<instrument>/`.
- **Import / Export:** Opens or exports any `.vgpreset` (or `.json`) file from disk into the active instrument.
- **Native VST3 Integration:** Inside `VibeVolt.vst3`, the preset manager automatically creates `<Documents>/VibeVolt/presets/<instrument>/` on first run (`C:\Users\<User>\Documents\VibeVolt\presets\<instrument>\` on Windows, `~/Documents/VibeVolt/presets/<instrument>/` on macOS/Linux).
