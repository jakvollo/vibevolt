# VibeVolt — Native C++20 Vintage Synth & Drum Machine VST3 Studio

> **Language / Język:** **English** · [Polski (`README.pl.md`)](README.pl.md)

An open-source, 100% **native C++20 + Blend2D VST3 studio** combining **14 vintage-modeled synthesizers and drum machines**, **34 circuit-modeled FX processors** (independently on all 14 channels and on the master bus), a **14-channel Multi-Out mixer (15 stereo pairs)**, **251 factory presets**, and **1333 deterministic VST3 automation parameters** — compiled into a single standalone `VibeVolt.vst3` binary (~8 MB) with zero WebView2, zero JavaScript runtime, and zero external runtime dependencies.

> **Authorship & AI-Generated Code:** All source code in this repository is generated entirely by AI under the direct supervision and verification of the project author. Every concept, architectural direction, feature specification, sonic critique, UX decision, and release roadmap is conceived, directed, and approved by the human project author.

![VibeVolt — SH LOL with TIE/REST 16-step sequencer and active instrument pills](docs/images/vibevolt-shlol.png)

---

## Highlights (v39)

- **100% Native C++20 DSP Engine (Zero QuickJS / WebView2):**
  - ~**160 ms** plugin load time, **0.1–2.0%** RT CPU usage, zero heap allocations on the audio thread (`processMultiBus`), strict `/fp:precise` arithmetic.
  - **Sample-accurate MIDI sub-block slicing** and zero click cooldown (`WM_LBUTTONDBLCLK` routed straight to pads and keys) — fast staccato playing and rapid drum pad triggering register 100% of hits.
  - **Physical DSP Power-Off (`[X]`) + Auto-Wake:** unloading an unused instrument releases its DSP state, outputs exact `0.0`, and consumes **0% CPU**; incoming MIDI or keyboard play automatically wakes the synth with live UI sync and full Macro/ModWheel route restoration.
- **DSP Stability & Purity Audit (New in v39):**
  - **Zero phantom vibrato/drift at `LFO = 0%`:** `REAL ENV: OFF` disables periodic analog VCO pitch drift (`driftMult = 0.0`, full thermal drift active when `REAL ENV: ON`), all 9 LFO synths cleanly stop at `0Hz` (`0.0` output), and non-zero LFO depth defaults are zeroed while preserving `1333/1333` `vstId` parity.
  - **Authentic `Vuno-106` Chorus `I+II`:** recalibrated MN3009 BBD Mode `I+II` to shallow `0.32 ms` stereo shimmer (`±10.7 cents`) instead of heavy Doppler pitch wobble.
  - **Global Mod Wheel broadcast + UI/Defaults parity:** `modWheel()` clears inactive synths cleanly, `vibevolt_defaults.h` matches `preset[0]` 1:1 across all 14 instruments (including `Vuno Macro Pad` routes), fader hitboxes match 1:1 with rendered caps, legacy theme IDs auto-migrate cleanly, and the Settings Changelog is scrollable.
- **Pro-Plugin 2.5D UI Overhaul, 3D Keybed & 5 Flagship Themes (v38):**
  - 2.5D machined knobs, milled fader scales, micro-grain textures, taller 3D beveled keybed (`FULL` / `HIDE`), independent per-macro scrollbar (`>3` targets), and collapsible Theme Settings.
  - **5 flagship built-in hardware-styled themes** (`Obsidian Studio`, `Bakelite 1974`, `Silver Hi-Fi`, `Phosphor CRT`, `Cyber Matrix LED`) selectable from a compact unlimited **`< [Dropdown] >`** picker alongside custom packs from `Documents/VibeVolt/themes/packs/`.
- **`Vuno-106` 1:1 Analog Signal Chain, Held-Note Retrigger Fix & Punchy Synth Presets (v37):**
  - Fixed held-note retriggering on parameter release / OS key repeat (`WM_CAPTURECHANGED` / `WM_KEYDOWN`) and added zipper-free 3.5 ms parameter smoothing for seamless DAW automation.
  - Aligned **`Vuno-106`** 1:1 with the classic hardware signal chain: `DCO (DC-compensated pulse + punchy sub) → IR3109 24 dB OTA VCF (7.2-oct ENV sweep) → BA662 VCA → global post-VCA 4-position HPF (+3.8 dB 125 Hz Bass Boost) → MN3009 BBD Stereo Chorus (2-pole 9.5 kHz reconstruction LPF + complementary stereo phase)` + Triangle LFO.
  - Curated aggressive bass/lead & macro presets — including **`Vuno Macro Pad`**, **`Raw 106 Punch Synth Bass`**, **`Acid Sub Growl 106`**, and **`Razor BBD Synth Lead`** (**251 factory presets**).
- **Full-Engine Undo/Redo, 6-Shape `OV-Xa` LFO & Pure Note-Velocity Modulation (v36):**
  - **`Ctrl+Z` / `Ctrl+Y` (Curved Arrow Buttons) UI+DSP Undo/Redo** reverts every knob, fader, switch, dropdown, preset, cable, sequence, and host param while ignoring pure tab switches; **`OV-Xa`** has **6 LFO waveforms** (`SINE`, `TRI`, `SAW`, `R-SAW`, `SQR`, `S&H`) with smooth LFO PWM boundaries and accurate LFO Hz readouts; **`VELOCITY`** modulation is purely note-velocity driven (knobless card).
- **Live Sequencer Workflow, Mono Legato, `Host Stop = Panic`, `RND` & `MULTI` Marquee (v35):**
  - Phase-locked **`ALL` / `STOP`** launch, momentary **`REP`** (`1/2/4/8` steps), step drag-paint, undoable **`CLR`**, 4 slots **`A B C D`** + bar-quantized **`CHN`** Pattern Chain, true last-note-priority **`MonoNoteStack`** legato, `Host Stop = Panic`, **`RND`** randomizer, translucent blue **`MULTI`** marquee selection, and rebuilt VDS-V Cymbals (**`EXT: OFF` remains 100% bit-exact**).
- **Lemons VDS-V & LeanDrum LM-V — Faithful Vintage Hardware Architecture:**
  - `Lemons VDS-V`: up to **16 adaptive hex pads** (drag-reorder, Choke Groups `G1–G4`, 1:1 MIDI Learn), bit-exact 1981 circuit path (`EXT: OFF`), full-panel **`EXTENDED`** deck closed via `[X]`/`Esc`, and 5×16 Cymbal Workshops.
  - `LeanDrum LM-V`: custom 8-bit CCITT μ-law acoustic modal EPROM banks through stepped **AM6070 ZOH** DAC and **4-pole `CEM3320` filter (~30 ms attack CV) on Bass, Toms, and Conga**.
- **Persistent User Configuration, Clean `Brand · Model` Tooltips & `ENG / PL` Localization:**
  - Global per-user `userconfig.json` (language, Theme A/B, theme pack, font, selector mode, UI scale `75–150%`, `Host Stop = Panic`), clean short model names in UI with full **`Brand · Model`** hardware tooltips, and **1333/1333 deterministic VST3 parameter IDs** (100% backward compatible with v26–v38 sessions).

---

## All 14 Instruments & Hardware Revisions

### Melodic Synthesizers (10)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **Minimooo Model V** | 1970 | `Rev 1 (Discrete 3046)` / `Rev 2 (μA726 Heated)` | 3× PolyBLEP VCO, nonlinear CP3 mixer, 2× oversampled ZDF 24 dB/oct transistor ladder | 19 |
| **CARP 2600** | 1971 | `Rev 1 (4012 Ladder)` / `Rev 2 (4072 Filter)` | Semi-modular 3× VCO console, Ring Mod, Sample & Hold, 4012/4072 VCF, spring reverb tank | 18 |
| **MVS20** | 1978 | `Rev 1 (Discrete V35)` / `Rev 2 (LM13600 OTA)` | Dual Sallen-Key HPF + LPF, interactive cable Patchbay, Momentary trigger | 19 |
| **Profit-5** | 1978 | `Rev 2 (SSM2040)` / `Rev 3 (CEM3320/3340)` | 5 voices, Poly-Mod matrix, Hard Sync, Mono/Poly Unison | 19 |
| **OV-Xa** | 1980 | `OV-Xa 12dB (CEM SVF)` / `OV-Xa 24dB` / `Discrete 12dB SVF` | 8 voices, CEM3320 / Discrete SVF with continuous `MORPH` & `BP`, per-voice pan, Unison | 19 |
| **SH LOL** | 1982 | `Stock 1982` / `NovaMod (Sub→VCF FM)` | CEM3340 + Sub-oscillator (`-1/-2 oct`), IR3109, Arpeggiator & 16-step sequencer (`TIE`/`REST`, `RND`, `±ST`, `±OCT`, `REC`) | 19 |
| **Yahaha XD7** | 1983 | `Mk I (BA9221 12-bit DAC)` / `Mk II (16-bit Clean DAC)` | 16 voices, 6-operator FM, all 32 YM21280 algorithms (visual 4×4 picker), Tomisawa feedback | 17 |
| **Vuno-106** | 1984 | `Vuno-106 (+3dB HPF)` / `Vuno-60 (Hot IR3109)` | 6-voice DCO, IR3109 OTA filter, MN3009 analog BBD stereo Chorus (`I`, `II`, `I+II`) | 19 |
| **X-Panda** | 1984 | `X-Panda (6-Voice Classic)` / `Vatrix-12 (12-Voice Spread)` | 2× CEM3374 Linear FM, 15-mode CEM3372 pole-mix filter, 6-slot modulation matrix | 16 |
| **VP-8000** | 1997 | `VP-8000 (1997 16-bit)` / `VP-8080 (Clean Rack)` | HyperSaw (7× Saw), Feedback Oscillator, 12/24 dB multimode SVF, built-in Chorus & Delay | 18 |

### Drum Machines (4)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analog Bridged-T resonators + 6-oscillator metallic network, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Up to **16 adaptive pads** (drag-reorder + Choke G1–G4), 1981 circuit + **`EXTENDED`** (`BASIC` + 6 blocks, 24-mode B20/China cymbals), **1:1 MIDI Learn**, `PSU SAG`, 5×16 Cymbal Workshops | 21 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Acoustic 8-bit CCITT μ-law EPROMs, **AM6070 ZOH**, **4-pole `CEM3320` w/ ~30 ms attack CV** (BD/Toms/Conga), Choke G1–G4, 1:1 MIDI | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analog BD/SD/Toms/RS/CP + 6-bit ZOH PCM cymbals/hats, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |

Total: **251 factory presets** (embedded inside the binary and synced as `.vgpreset` files in [`presets/`](presets/)).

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

1. Download the latest **`VibeVolt-v39-Windows-x64-VST3-Host`** artifact from the **Actions** tab ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
2. Extract the archive and run **`install-vst3.bat`** (or manually copy `VibeVolt.vst3` to `C:\Program Files\Common Files\VST3\VibeVolt.vst3`).
3. Rescan VST3 plugins in your DAW and load **VibeVolt**.

> User settings, custom presets (`.vgpreset`), and custom theme packs are stored outside the binary in your user directories:
> - `%APPDATA%\VibeVolt\userconfig.json` *(persistent global UI & language preferences)*
> - `Documents\VibeVolt\presets\<instrument>\` *(also accessible via Preset Browser Import/Export)*
> - `Documents\VibeVolt\themes\packs\`

---

## Controls & Shortcuts

- **Computer Keyboard (QWERTY):** lower octave `Z X C V B N M` (sharps `S D G H J`), upper octave `Q W E R T Y U I O P` (sharps `2 3 5 6 7 9 0`).
- **Undo / Redo & `RND` Randomize:** `Ctrl+Z` / `Ctrl+Y` (`Ctrl+Shift+Z`) or curved arrow Undo/Redo buttons on the Compact Strip; `RND` randomizes the synth patch without altering volume, BPM, or revision.
- **Knobs & Sliders:** vertical drag (`Shift` = fine precision), mouse wheel, double-click = reset to default; in **`MULTI`** mode, drag a blue marquee box on the panel background to multi-select controls at once.
- **Right-click on any parameter:** opens the context menu (exact value input, canonical ID, VST3 parameter index, Macro / Velocity / Mod Wheel routing; `VELOCITY` modulates targets purely from note velocity).
- **Sequencers (`808`, `909`, `LM-V`, `VDS-V`, `SH LOL`):** drag across steps to paint on/off; hold **`REP`** to repeat live (right-click cycles `1/2/4/8` steps); **`A B C D`** sequence snapshot slots (LMB load/save, RMB save, Shift+RMB clear, wheel sets **`CHN`** chain bars `0–8`); TopBar **`ALL` / `STOP`** launches/stops all DSP-active sequencers in phase.
- **Drum Choke Groups (`808`, `909`, `LM-V`, `VDS-V`):** right-click any drum voice/pad to assign `Choke: OFF / G1–G4` (4 ms click-free fade-out).
- **Lemons VDS-V:** `+ PAD` clones or adds from templates (up to 16 pads); **drag-and-drop pads** to reorder while keeping stable ID & 1:1 MIDI note; **right-click on a pad** for MIDI Learn, Choke Group, rename, `DRUM/METAL`, duplicate, and delete; `EXTENDED ▸` closes via **`[X]`** / `Esc`.
- **Settings (gear icon):** `ENGLISH (DEFAULT)` / `POLSKI (PL)` language selector, Theme A/B, compact unlimited theme dropdown (**5 flagship built-in hardware-styled themes** + custom disk packs), UI scale `75–150%`, font mode, instrument selector position, `REAL ENV`, **`HOST STOP = PANIC`**, and scrollable version history (`v39 · CHANGES`).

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
│   ├── generated/            # Embedded C++ assets (param map, 251 presets, themes, TTF fonts)
│   ├── tools/ui_snapshot.cpp # Headless PNG snapshot renderer for UI verification
│   └── CMakeLists.txt
├── src/state/                # Source definitions for 14 instruments, 251 presets, and 1333 VST3 params
├── presets/                  # 251 synced .vgpreset files grouped by instrument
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
