# VibeVolt Preset File Format (`.vgpreset`)

All factory and user presets in **VibeVolt** share a portable, human-readable **`.vgpreset`** JSON file format stored in a **single flat `presets/` folder** (`presets/<instrument>_<filename>.vgpreset` in the repository, and `<Documents>/VibeVolt/presets/` inside the native VST3 plugin).

Instrument ownership is declared directly inside each file's JSON `"instrument"` field — so you can drop or unzip an entire multi-instrument preset pack directly into `Documents/VibeVolt/presets/` with zero manual subfolder sorting.

## Directory Structure (`presets/` & `Documents/VibeVolt/presets/`)

```text
Documents/VibeVolt/presets/
├── modelv_01_init.vgpreset
├── modelv_02_lucky_lead_evp.vgpreset
├── xd7_abyssal_fm_evolving_pad.vgpreset
├── vdsv_hex_metal_annihilator_4_bar.vgpreset
└── MyCustomPack/                   # Optional pack subfolder — scanned recursively by JSON "instrument"
    ├── custom_lead.vgpreset
    └── custom_pad.vgpreset
```

*(Legacy `presets/<instrumentId>/` subfolders remain 100% transparently readable for backward compatibility.)*

Run `node --experimental-strip-types scripts/sync-presets.mjs` to regenerate all **521** factory flat `.vgpreset` files cleanly from `src/state/presets*.ts`.

## External packs

A pack is just a folder of `.vgpreset` files copied into `Documents/VibeVolt/presets/`. The former `Expansion-1` pack is now part of the factory bank (`src/state/presetsExpansion.ts`). Do not keep packs inside `presets/`: `sync-presets.mjs` wipes it on every run.

## File Schema (`VoltPresetFile`)

```json
{
  "format": "vibevolt-preset",
  "version": 1,
  "instrument": "vp8000",
  "name": "Trance HyperSaw Anthem",
  "category": "Lead",
  "author": "Factory",
  "filename": "vp8000_01_trance_hypersaw_anthem.vgpreset",
  "params": {
    "revision": "vp8000_1997",
    "osc1Wave": "hypersaw",
    "osc1Ctrl1": 0.62,
    "osc1Ctrl2": 0.72,
    "cutoff": 0.68,
    "resonance": 0.24
  },
  "channelFx": { "...": "..." },
  "masterLevel": 1.0
}
```

*(Legacy v26–v32 `.vgpreset` files and `"volt-and-grit-preset"` headers remain 100% readable via `vst3/src/dsp/LegacyAliases.h`.)*

## Saving & Loading Custom Presets

- **Preset Browser:** Groups all presets by category (`Init`, `Bass`, `Lead`, `Pad`, `Brass & Poly`, `Keys & Bells`, `Arp & Seq`, `SFX & Perc`, `Drum Kits`) plus a dedicated `USER (.vgpreset)` section showing each entry's filename or pack name.
- **Save:** Snapshots the full instrument state — including `revision`, panel parameters, sequencer patterns, patchbay cables, custom drum pads, per-channel FX, and `masterLevel` — flat into `<Documents>/VibeVolt/presets/<instrument>_<name>.vgpreset`.
- **Import / Export:** Opens or exports any `.vgpreset` (or `.json`) file from disk into the active instrument.
- **Native VST3 Integration:** Inside `VibeVolt.vst3`, the preset manager automatically creates the single `<Documents>/VibeVolt/presets/` folder on first run (`C:\Users\<User>\Documents\VibeVolt\presets\` on Windows, `~/Documents/VibeVolt/presets/` on macOS/Linux) and matches every file automatically via its JSON `"instrument"` field.
