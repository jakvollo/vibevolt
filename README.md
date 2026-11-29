# VibeVolt — Native C++20 Vintage Synth & Drum Machine VST3 Studio

> **Language / Język:** **English** · [Polski (`README.pl.md`)](README.pl.md)
> **Full DevDoc, Architecture, MIDI Maps, Roadmap & Changelog:** [`docs/DEVDOC.md`](docs/DEVDOC.md) ([Polski](docs/DEVDOC.pl.md))

An open-source, 100% **native C++20 + Blend2D VST3 studio** combining **14 vintage-modeled synthesizers and drum machines**, **34 circuit-modeled FX processors** (independently on all 14 channels and on the master bus), a **14-channel Multi-Out mixer (15 stereo pairs)**, **239 factory presets**, and **1333 deterministic VST3 automation parameters** — compiled into a single standalone `VibeVolt.vst3` binary (~8 MB) with zero WebView2, zero JavaScript runtime, and zero external runtime dependencies.

![VibeVolt — SH LOL with TIE/REST 16-step sequencer and active instrument pills](docs/images/vibevolt-shlol.png)

---

## Highlights (v33)

- **100% Native C++20 DSP Engine (Zero QuickJS / WebView2):**
  - ~**160 ms** plugin load time, **0.1–2.0%** RT CPU usage, zero heap allocations on the audio thread (`processMultiBus`), strict `/fp:precise` arithmetic.
  - **Sample-accurate MIDI sub-block slicing** and zero click cooldown (`WM_LBUTTONDBLCLK` routed straight to pads and keys) — fast staccato playing and rapid drum pad triggering register 100% of hits.
  - **Physical DSP Power-Off:** powering down an unused instrument releases its DSP state, outputs exact `0.0`, and consumes **0% CPU**.
- **Persistent User Configuration & Full `ENG / PL` Localization (New in v33):**
  - Global per-user settings stored outside DAW projects in `userconfig.json` (language, theme layout, color pack, font mode, selector position, UI scale) with safe fallback to English defaults on missing or corrupt files.
  - Full English and Polish interface localization; always boots in **English** by default until switched in Settings.
  - Complete brand-free studio naming across all 14 instruments, 34 FX circuits, 239 presets, VST3 bus labels, and internal source identifiers while preserving **1333/1333 deterministic VST3 parameter IDs** and legacy v26–v32 session / `.vgpreset` compatibility via FNV-1a alias mapping.
- **Lemons VDS-V — Up to 16 Dynamic Hex Pads + `EXTENDED` Mode:**
  - Starts with 7 classic hexagonal pads (100% faithful 1981 circuit path with `EXT: OFF` — bit-exact bypass!), expandable via **`+ PAD`** up to **16 pads** (cloning the active pad with exact `Hz` pitch conversion, or studio-tuned templates: `Open Hi-Hat`, `Ride`, `Crash`, `China`, `Splash`, `Multi-Clap`, `Rim`, `Snare 2`, `Sub Kick`, `Floor Tom`).
  - Adaptive pad layout within the fixed panel frame (`1–7` large hexagons → `8–12` compact `3×4` hex grid → `13–16` `4×4` grid), right-click context menu, and hardware **MIDI Learn**.
  - Full-panel **`EXTENDED`** deck closed via **`[X]`** or `Esc`, uniting a dedicated left **`BASIC`** column (all 10 core knobs: `Pitch`, `Sweep`, `Decay`, `SSM2044`, `Balance`, `Click/Bell`, `Level`, `Pan`, `Master`, `PSU Sag`) with 6 deep synthesis blocks: `Tone / Metallic Alloy & FM` (`Sine/Tri/Saw/Pulse`, `EPROM 2732 / 6-Osc CMOS XOR / 24-Partial Coupled B20 Bronze / Conical China`, `Sub`, `FM`, `Bessel Harmonics`, `Sweep Time/Curve`), `Noise, Snare Wire & Wash`, `Transient & Exciter` (`Click / Stick / Beater / Rim / 3-Partial Bell / Studio Multi-Clap`), `Filter (SSM2044 / SVF up to 21.8 kHz) & EQ`, `Drive + Drive Bias + Punch + Bit/Clock + Stereo Width`, and `Articulation` (`Choke G1–G4`, `Attack Swell`, `Exp/Punch/Gated`, `Flam/Drag/2x–4x Roll`, `Vel→Timbre`, `Humanize`).
- **LeanDrum LM-V — Faithful Hardware Signal Path & Acoustic Modal Synthesis:**
  - Custom 8-bit CCITT μ-law EPROM banks synthesized with 4-layer physical modeling (Bessel membrane modes, 1.4 ms delayed snare wire resonator, 8-person studio handclap, baked 1982 dry-booth early reflections + console preamp saturation prior to quantization).
  - Exact 1982 playback architecture: stepped **AM6070 Zero-Order Hold (ZOH)** DAC feeding a **4-pole `CEM3320` filter (24 dB/oct, ~30 ms attack CV pulse) strictly on Bass, Toms, and Conga**, while Snare/Clap/Cymbals run directly through the `4558` op-amp path.
- **1:1 GM Drum MIDI Mapping:**
  - All 4 drum machines (`808`, `909`, `LeanDrum LM-V`, `Lemons VDS-V`) map every voice to **one unique MIDI note** starting at `C2 = 36` — zero octave wrap-around, plus full per-pad **MIDI Learn** on Lemons VDS-V.
- **Native Blend2D Vector UI (60 FPS):**
  - Compact, scroll-free `1200×680` layout with **1:1 aspect-locked scaling** (`75% / 85% / 100% / 125% / 150%`), **Theme A: Tonal Matte** and **Theme B: Dual-Deck Ring**, embedded fonts, `REAL ENV` temperature/humidity simulation, 15 stereo Multi-Out buses, and full `VELOCITY` / `MOD WHEEL` hardware bypass.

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
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analog Bridged-T resonators + 6-oscillator metallic network, 1:1 MIDI, 16-step sequencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Up to **16 adaptive pads**, 1981 circuit + **`EXTENDED`** (`BASIC` + 6 blocks, 24-mode B20 cymbals), **1:1 MIDI Learn**, `PSU SAG` | 16 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Acoustic 8-bit CCITT μ-law EPROMs, **AM6070 ZOH**, **4-pole `CEM3320` w/ ~30 ms attack CV** (BD/Toms/Conga), 1:1 MIDI | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analog BD/SD/Toms/RS/CP + 6-bit ZOH PCM cymbals/hats, 1:1 MIDI, 16-step sequencer | 16 |

Total: **239 factory presets** (embedded inside the binary and synced as `.vgpreset` files in [`presets/`](presets/)).

---

## Studio FX Rack — 34 Circuit-Modeled Processors (Master + 14× Channel FX)

The 6-slot FX rack runs both as a **Global Master FX Rack** and **independently on every one of the 14 channels** (switch scope via `MASTER` / `MOOO` .. `VDSV` on the FX Rack header bar):

| FX Slot | Circuit Models | Highlights |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (2nd-order SVF gyrators `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** on analog stages, built-in pre-gain **Boost (`0 / +12 / +24 dB`, wheel ±2 dB)**, continuous `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` on Master & all 14 channels |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Optional tempo sync (`SYNC` to host BPM) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Independent L/R times + `L·SY` / `R·SY` BPM Sync, **Ping-Pong**, dynamic Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-band studio tonal shaping |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + live scope view |

![Studio FX Rack — TAR with +24dB Boost and 2290 Duck Delay](docs/images/vibevolt-fx-rack.png)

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

1. Download the latest **`VibeVolt-v33-Windows-x64-VST3-Host`** artifact from the **Actions** tab ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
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
- **Lemons VDS-V:** `+ PAD` clones the selected pad or adds from templates (up to 16 pads); **right-click on a pad** opens MIDI Learn, rename, `DRUM/METAL` card toggle, duplicate, and delete; `EXTENDED ▸` opens the full drum synthesis deck with the `BASIC` column and **`[X]`** / `Esc` close.
- **SH LOL Sequencer:** **right-click a step** cycles `NOTE → TIE → REST → NOTE`, and `REC` records steps live from keyboard or MIDI.
- **Settings (gear icon):** `ENGLISH (DEFAULT)` / `POLSKI (PL)` language selector, Theme A/B, UI scale `75–150%`, font mode, instrument selector position, `REAL ENV` simulation, and version history (`v33 · CHANGES`).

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
│   ├── generated/            # Embedded C++ assets (param map, 239 presets, themes, TTF fonts)
│   ├── tools/ui_snapshot.cpp # Headless PNG snapshot renderer for UI verification
│   └── CMakeLists.txt
├── src/state/                # Source definitions for 14 instruments, 239 presets, and 1333 VST3 params
├── presets/                  # 239 synced .vgpreset files grouped by instrument
├── themes/                   # Built-in color themes, A/B layouts, and example theme packs
├── scripts/                  # Native C++ asset generator and .vgpreset synchronizer
└── docs/                     # Bilingual DevDoc + Changelog (DEVDOC.md / DEVDOC.pl.md), Schematics, Multi-Out, .vgpreset
```

---

## Documentation & License

- **Project DevDoc (Philosophy, Architecture, `EXTENDED` Spec, MIDI Maps, Roadmap & Full Changelog):** [`docs/DEVDOC.md`](docs/DEVDOC.md) · [`docs/DEVDOC.pl.md`](docs/DEVDOC.pl.md)
- Circuit architectures, filters & revision differences: [`docs/SCHEMATICS.md`](docs/SCHEMATICS.md)
- 15-bus stereo Multi-Out DAW routing: [`docs/VST_MULTI_OUT.md`](docs/VST_MULTI_OUT.md)
- `.vgpreset` file specification: [`docs/PRESET_FILES.md`](docs/PRESET_FILES.md)
- License: [GNU GPLv3](LICENSE) *(applies to the software source code; all music and audio rendered with VibeVolt is 100% yours to release and use commercially without royalties or fees)*
