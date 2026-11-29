# VibeVolt — Native C++20 Vintage Synth & Drum Machine VST3 Studio

> **Language / Język:** **English** · [Polski (`README.pl.md`)](README.pl.md)

An open-source, 100% **native C++20 + Blend2D VST3 studio** combining **14 vintage-modeled synthesizers and drum machines**, **34 circuit-modeled FX processors** (independently on all 14 channels and on the master bus), a **14-channel Multi-Out mixer (15 stereo pairs)**, **244 factory presets**, and **1333 deterministic VST3 automation parameters** — compiled into a single standalone `VibeVolt.vst3` binary (~8 MB) with zero WebView2, zero JavaScript runtime, and zero external runtime dependencies.

> **Authorship & AI-Generated Code:** All source code in this repository is generated entirely by AI under the direct supervision and verification of the project author. Every concept, architectural direction, feature specification, sonic critique, UX decision, and release roadmap is conceived, directed, and approved by the human project author.

![VibeVolt — SH LOL with TIE/REST 16-step sequencer and active instrument pills](docs/images/vibevolt-shlol.png)

---

## Highlights (v34)

- **100% Native C++20 DSP Engine (Zero QuickJS / WebView2):**
  - ~**160 ms** plugin load time, **0.1–2.0%** RT CPU usage, zero heap allocations on the audio thread (`processMultiBus`), strict `/fp:precise` arithmetic.
  - **Sample-accurate MIDI sub-block slicing** and zero click cooldown (`WM_LBUTTONDBLCLK` routed straight to pads and keys) — fast staccato playing and rapid drum pad triggering register 100% of hits.
  - **Physical DSP Power-Off:** powering down an unused instrument releases its DSP state, outputs exact `0.0`, and consumes **0% CPU**.
- **Drum Choke Groups, Cymbal Workshops & Pad Reordering (New in v34):**
  - Click-free 4 ms **Choke Groups (`OFF / G1–G4`)** across all 4 drum machines (`808`, `909`, `LeanDrum LM-V`, `Lemons VDS-V`) via right-click on any drum voice/pad (defaults to `OFF`, preserving bit-exact `EXT: OFF`).
  - Rebuilt Oriental **China** engine, retuned **Ride** & **Splash**, plus **5 dedicated 16-variant Workshop presets** (`Workshop: 16x Ride`, `16x Splash`, `16x China`, `16x Crash`, `16x Open HH`) on `Lemons VDS-V` mapped to `C2–D#3` with `G1` choke for instant A/B auditioning (**244 total factory presets**).
  - **Drag-and-drop pad reordering** on `Lemons VDS-V` — swap visual pad positions freely while each pad keeps its stable ID and 1:1 MIDI note.
- **FX Rack Ergonomics, Calibrated Modulation & Built-in Theme Packs (New in v34):**
  - **FX Rack follows the active instrument selector** automatically with a clean **`INSTRUMENT · <NAME>` | `MASTER (MIX)`** segmented toggle in the header.
  - **Stereo Delay `LINK` L/R** mode with ~14 ms smooth per-sample delay-time slew (zero clicks or buffer resets) and **exact Hz-calibrated Modulation `RATE`** (`0.06–6.60 Hz`) unified across all 6 modulation circuits.
  - **4 built-in example theme packs** (`Midnight Amber`, `Nordic Lab`, `Phosphor CRT`, `Synthwave Dusk`) selectable right in Settings alongside custom packs from `Documents/VibeVolt/themes/packs/`.
- **Persistent User Configuration & Full `ENG / PL` Localization:**
  - Global per-user settings stored outside DAW projects in `userconfig.json` (language, theme layout, color pack, font mode, selector position, UI scale) with safe fallback to English defaults on missing or corrupt files.
  - Complete brand-free studio naming while preserving **1333/1333 deterministic VST3 parameter IDs** and legacy v26–v32 session / `.vgpreset` compatibility via FNV-1a alias mapping.
- **Lemons VDS-V — Up to 16 Dynamic Hex Pads + `EXTENDED` Mode:**
  - Starts with 7 classic hexagonal pads (100% faithful 1981 circuit path with `EXT: OFF` — bit-exact bypass!), expandable via **`+ PAD`** up to **16 pads** (cloning or studio templates), adaptive grid (`1–7` / `8–12` / `13–16`), right-click context menu, drag-reorder, and hardware **MIDI Learn**.
  - Full-panel **`EXTENDED`** deck closed via **`[X]`** or `Esc`, uniting a dedicated left **`BASIC`** column with 6 deep synthesis blocks (`Tone / Metallic Alloy & FM`, `Noise, Snare Wire & Wash`, `Transient & Exciter`, `Filter up to 21.8 kHz & EQ`, `Drive/Bias/Punch/BitClk/Width`, `Articulation`).
- **LeanDrum LM-V — Faithful Hardware Signal Path & Acoustic Modal Synthesis:**
  - Custom 8-bit CCITT μ-law EPROM banks synthesized with 4-layer physical modeling feeding stepped **AM6070 Zero-Order Hold (ZOH)** DAC and **4-pole `CEM3320` filter (~30 ms attack CV pulse) strictly on Bass, Toms, and Conga**.
- **Native Blend2D Vector UI (60 FPS):**
  - Compact, scroll-free `1200×680` layout with **1:1 aspect-locked scaling** (`75% / 85% / 100% / 125% / 150%`), **Theme A: Tonal Matte**, **Theme B: Dual-Deck Ring**, 4 built-in color packs, embedded fonts, `REAL ENV` temperature/humidity simulation, 15 stereo Multi-Out buses, and full `VELOCITY` / `MOD WHEEL` hardware bypass.

---

## All 14 Instruments & Hardware Revisions

### Melodic Synthesizers (10)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **Minimooo Model V** | 1970 | `Rev 1 (Discrete 3046)` / `Rev 2 (μA726 Heated)` | 3× PolyBLEP VCO, nonlinear CP3 mixer, 2× oversampled ZDF 24 dB/oct transistor ladder | 18 |
| **CARP 2600** | 1971 | `Rev 1 (4012 Ladder)` / `Rev 2 (4072 Filter)` | Semi-modular 3× VCO console, Ring Mod, Sample & Hold, 4012/4072 VCF, spring reverb tank | 18 |
| **MVS20** | 1978 | `Rev 1 (Discrete V35)` / `Rev 2 (LM13600 OTA)` | Dual Sallen-Key HPF + LPF, interactive cable Patchbay, Momentary trigger | 18 |
| **Profit-5** | 1978 | `Rev 2 (SSM2040)` / `Rev 3 (CEM3320/3340)` | 5 voices, Poly-Mod matrix, Hard Sync, Mono/Poly Unison | 18 |
| **OV-Xa** | 1980 | `OV-Xa 12dB (CEM SVF)` / `OV-Xa 24dB` / `Discrete 12dB SVF` | 8 voices, CEM3320 / Discrete SVF with continuous `MORPH` & `BP`, per-voice pan, Unison | 18 |
| **SH LOL** | 1982 | `Stock 1982` / `NovaMod (Sub→VCF FM)` | CEM3340 + Sub-oscillator (`-1/-2 oct`), IR3109, Arpeggiator & 16-step sequencer (`TIE`/`REST`, `RND`, `±ST`, `±OCT`, `REC`) | 18 |
| **Yahaha XD7** | 1983 | `Mk I (BA9221 12-bit DAC)` / `Mk II (16-bit Clean DAC)` | 16 voices, 6-operator FM, all 32 YM21280 algorithms (visual 4×4 picker), Tomisawa feedback | 17 |
| **Vuno-106** | 1984 | `Vuno-106 (+3dB HPF)` / `Vuno-60 (Hot IR3109)` | 6-voice DCO, IR3109 OTA filter, MN3009 analog BBD stereo Chorus (`I`, `II`, `I+II`) | 17 |
| **X-Panda** | 1984 | `X-Panda (6-Voice Classic)` / `Vatrix-12 (12-Voice Spread)` | 2× CEM3374 Linear FM, 15-mode CEM3372 pole-mix filter, 6-slot modulation matrix | 16 |
| **VP-8000** | 1997 | `VP-8000 (1997 16-bit)` / `VP-8080 (Clean Rack)` | HyperSaw (7× Saw), Feedback Oscillator, 12/24 dB multimode SVF, built-in Chorus & Delay | 18 |

### Drum Machines (4)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analog Bridged-T resonators + 6-oscillator metallic network, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Up to **16 adaptive pads** (drag-reorder + Choke G1–G4), 1981 circuit + **`EXTENDED`** (`BASIC` + 6 blocks, 24-mode B20/China cymbals), **1:1 MIDI Learn**, `PSU SAG`, 5×16 Cymbal Workshops | 21 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Acoustic 8-bit CCITT μ-law EPROMs, **AM6070 ZOH**, **4-pole `CEM3320` w/ ~30 ms attack CV** (BD/Toms/Conga), Choke G1–G4, 1:1 MIDI | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analog BD/SD/Toms/RS/CP + 6-bit ZOH PCM cymbals/hats, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |

Total: **244 factory presets** (embedded inside the binary and synced as `.vgpreset` files in [`presets/`](presets/)).

---

## Studio FX Rack — 34 Circuit-Modeled Processors (Master + 14× Channel FX)

The 6-slot FX rack runs both as a **Global Master FX Rack** and **independently on every one of the 14 channels** — automatically following the active instrument selected in the main selector, with an **`INSTRUMENT · <NAME>` | `MASTER (MIX)`** segmented toggle right in the FX Rack header:

| FX Slot | Circuit Models | Highlights |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (2nd-order SVF gyrators `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** on analog stages, built-in pre-gain **Boost (`0 / +12 / +24 dB`, wheel ±2 dB)**, continuous `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` on Master & all 14 channels |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Exact Hz-calibrated `RATE` (`0.06–6.60 Hz`) + optional tempo sync (`SYNC` to host BPM) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Independent L/R times + **`LINK` L/R** + `L·S` / `R·S` BPM Sync, ~14 ms smooth time slew, **Ping-Pong**, dynamic Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-band studio tonal shaping |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + live scope view |

![Studio FX Rack — TAR with +24dB Boost, 2290 Duck Delay LINK, and INSTRUMENT/MASTER header toggle](docs/images/vibevolt-fx-rack.png)

---

## Interface Gallery

| Lemons VDS-V (up to 16 adaptive hex pads + MIDI Learn) | Lemons VDS-V — `EXTENDED` Deck (`BASIC` + 6 blocks + `[X]`) |
|---|---|
| ![Lemons VDS-V](docs/images/vibevolt-vdsv.png) | ![Lemons VDS-V EXTENDED](docs/images/vibevolt-vdsv-extended.png) |

| Mixer 14 (Multi-Out + Physical DSP Power-Off) | Theme B: Dual-Deck Ring + Left Sidebar |
|---|---|
| ![Mixer 14](docs/images/vibevolt-mixer14.png) | ![Theme B: Dual-Deck Ring](docs/images/vibevolt-dualdeck.png) |

---

## Installing the VST3 Plugin (Windows x64)

1. Download the latest **`VibeVolt-v34-Windows-x64-VST3-Host`** artifact from the **Actions** tab ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
2. Extract the archive and run **`install-vst3.bat`** (or manually copy `VibeVolt.vst3` to `C:\Program Files\Common Files\VST3\VibeVolt.vst3`).
3. Rescan VST3 plugins in your DAW and load **VibeVolt**.

> User settings, custom presets (`.vgpreset`), and custom theme packs are stored outside the binary in your user directories:
> - `%APPDATA%\VibeVolt\userconfig.json` *(persistent global UI & language preferences)*
> - `Documents\VibeVolt\presets\<instrument>\` *(also accessible via Preset Browser Import/Export)*
> - `Documents\VibeVolt\themes\packs\`

---

## Controls & Shortcuts

- **Computer Keyboard (QWERTY):** lower octave `Z X C V B N M` (sharps `S D G H J`), upper octave `Q W E R T Y U I O P` (sharps `2 3 5 6 7 9 0`).
- **Knobs & Sliders:** vertical drag (`Shift` = fine precision), mouse wheel, double-click = reset to default.
- **Right-click on any parameter:** opens the context menu (exact value input, canonical ID, VST3 parameter index, Macro / Velocity / Mod Wheel routing).
- **Drum Choke Groups (`808`, `909`, `LeanDrum LM-V`, `Lemons VDS-V`):** right-click any drum voice/pad to assign `Choke: OFF / G1–G4` (4 ms click-free fade-out).
- **Lemons VDS-V:** `+ PAD` clones the selected pad or adds from templates (up to 16 pads); **drag-and-drop pads** to swap visual positions while preserving each pad's stable ID and 1:1 MIDI note; **right-click on a pad** opens MIDI Learn, Choke Group, rename, `DRUM/METAL` card toggle, duplicate, and delete; `EXTENDED ▸` opens the full drum synthesis deck with the `BASIC` column and **`[X]`** / `Esc` close.
- **SH LOL Sequencer:** **right-click a step** cycles `NOTE → TIE → REST → NOTE`, and `REC` records steps live from keyboard or MIDI.
- **Settings (gear icon):** `ENGLISH (DEFAULT)` / `POLSKI (PL)` language selector, Theme A/B, 4 built-in color packs (`Midnight Amber`, `Nordic Lab`, `Phosphor CRT`, `Synthwave Dusk`) + custom disk packs, UI scale `75–150%`, font mode, instrument selector position, `REAL ENV` simulation, and version history (`v34 · CHANGES`).

---

## Building from Source (C++20 + CMake)

### 1. Regenerate Embedded Assets (optional after editing `src/state/`)

```bash
node --experimental-strip-types scripts/generate-native-assets.mjs
node --experimental-strip-types scripts/sync-presets.mjs
```

### 2. Build Native Windows x64 VST3 Plugin

```powershell
cmake -S vst3 -B vst3/build -G "Visual Studio 17 2022" -A x64 -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=OFF
cmake --build vst3/build --config Release --target VibeVolt -j
```

### 3. Headless Linux/macOS UI Snapshot CLI (Blend2D Visual Regression)

```bash
cmake -S vst3 -B build-ui -DCMAKE_BUILD_TYPE=Release -DVIBEVOLT_BUILD_VST3=OFF
cmake --build build-ui -j
./build-ui/vibevolt-ui-snapshot ./ui-snapshots
```

---

## Repository Layout

```text
vibevolt/
├── vst3/
│   ├── src/
│   │   ├── dsp/              # Native C++20 DSP engine (14 instruments, 34 FX, Mixer 14, LegacyAliases, telemetry)
│   │   ├── ui/               # Native Blend2D UI (UiApp, I18n, UserConfig, Widgets, ThemeEngine, 14 panels, FX/Mixer)
│   │   ├── VibeVoltPlugin.*  # VST3 processor & controller (1333 params, Multi-Out, sample-accurate MIDI)
│   │   └── VibeVoltEditor_*  # Native Win32 / Cocoa window hosts
│   ├── generated/            # Embedded C++ assets (param map, 244 presets, themes, TTF fonts)
│   ├── tools/ui_snapshot.cpp # Headless PNG snapshot renderer for UI verification
│   └── CMakeLists.txt
├── src/state/                # Source definitions for 14 instruments, 244 presets, and 1333 VST3 params
├── presets/                  # 244 synced .vgpreset files grouped by instrument
├── themes/                   # Built-in color themes, A/B layouts, and example theme packs
├── scripts/                  # Native C++ asset generator and .vgpreset synchronizer
└── docs/                     # Schematics, Multi-Out routing, .vgpreset spec & screenshots
```

---

## Documentation & License

- Circuit architectures, filters & revision differences: [`docs/SCHEMATICS.md`](docs/SCHEMATICS.md)
- 15-bus stereo Multi-Out DAW routing: [`docs/VST_MULTI_OUT.md`](docs/VST_MULTI_OUT.md)
- `.vgpreset` file specification: [`docs/PRESET_FILES.md`](docs/PRESET_FILES.md)
- License: [GNU GPLv3](LICENSE) *(applies to the software source code; all music and audio rendered with VibeVolt is 100% yours to release and use commercially without royalties or fees)*
