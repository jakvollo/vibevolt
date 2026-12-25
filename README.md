# VibeVolt

> **Language / Język:** **English** · [Polski (`README.pl.md`)](README.pl.md)

**17 instruments · 675 presets · Native C++20 + Blend2D · Zero web runtime**

Play a screaming `3003` bassline, layer a `SH-LOL` melody, drop in `HEX-V` drums, — all inside one ultra-fast native studio. Send every instrument to its own DAW track.

[Why VibeVolt](#highlights) · [Themes](#themes) · [Listen](#songs) · [Sound & Physics](#sound) · [FX](#fx) · [Modulation](#mod) · [Get started](#start) · [Technical Architecture](#tech)

![HEX-V · Forgebit · Signal Through Fog](docs/images/forgebit-vdsv.png)

<a id="highlights"></a>

## Why VibeVolt stands apart

- **A complete 17-instrument vintage studio in one binary** — 13 circuit-modeled synths and 4 drum machines, each with its own panel, sequencer or arpeggiator, per-channel 6-stage FX rack, and dedicated stereo output.
- **Physical room physics (`REAL ENV`)** — dial temperature and humidity **per instrument** and hear analog pitch drift, oscillator stability, and filter response shift between a cold studio and a hot stage.
- **External audio through `EXT IN`** — route any DAW track into VibeVolt's sidechain, run it through its own saved **`EXT IN` FX rack**, blend it with your synths and drive modulators with **`EXT FLW`**.
- **Rhythmic modulation you can play like an instrument** — Euclidean/polyrhythmic LFO shapes (`3+3+2`, `5 IN 8`, `STEP 8`, `BOUNCE`), transient/RMS envelope followers on synth audio *and* external input, plus **128 isolated macro slots** so two instruments can each own a `"CHARACTER"` macro without ever colliding.
- **Six independent sequencers locked with one click** — `SYNC STEP` aligns running playheads once while preserving each part's local swing and `A–D` pattern chains. Hold `REP` for live stutters that always resume right after the last audible step.
- **Game-era sounds** — presets in the spirit of video games: 8-bit, 16-bit and console menus (`Super Dario Horse`, `Underwater Level`, `Wee Shop Bossa Keys`) plus a slow `Station Two Startup`. All synthesized, no samples.
- **Themes that redesign the instrument, not just its colours** — [see below](#themes).

<a id="themes"></a>

## New themes

![West 259 · Novabit](docs/images/novabit-west259.png)

- **`Novabit`** — detailed science fiction: living faders, iris patch sockets and hexagonal pads that send a wave of light on every hit.
- **`VOLT`** (default) — dark and legible, with knob rings lit in the colour of their section.

![MS-XX · VOLT](docs/images/volt-msxx.png)

- **`Forgebit`** — the pixel classic, now also in an optional **NEW** version behind a single toggle.
- **`Orbit`** — deep space, faders as ships holding a beam of light.
- **`Vector`, `Plotter`, `Cockpit`, `Rawbit`** — from a drafting table to lacquered panels with lit keys.

Several instruments also have their own light and dark panel variants.

**Want your own theme?** Paste the [ready-made prompt](docs/THEME_PROMPT.md) into any AI assistant, describe the look, and you get a `theme.json` to drop into your themes folder. No coding.

<a id="songs"></a>

## Three presets, one instant track

Load the same preset name on **3003**, **SH-LOL**, and the drum machine listed below. Hit **PLAY** on each part, then press **SYNC STEP** just left of tempo sync. Three independent sequencers lock together and arrange an eight-bar song automatically.

| Listen · MP3 | Drums | BPM | Bar order |
|---|---|---:|---|
| [Midnight Relay](docs/audio/midnight-relay.mp3) | 9009 | 120 | A A B B C C C D |
| [Signal Through Fog](docs/audio/signal-through-fog.mp3) | HEX-V | 96 | A A B B C C D D |
| [Velvet Circuit](docs/audio/velvet-circuit.mp3) | LM‑V | 112 | A A A B C C D D |

![SH-LOL · Matrix LED · Signal Through Fog](docs/images/matrix-shlol.png)

- **Perform live with `REP`.** Hold `REP` to loop 1, 2, 4, or 8 steps. Release it and playback continues cleanly from the step after the last one you heard. `SYNC BPM` copies tempo alone; `SYNC STEP` aligns running playheads while keeping local swing. DAW sync takes priority.
- **Build custom drum kits.** Clone any `HEX-V` pad, swap its voice engine, and expand up to **16 dynamic pads**. Drag pads into playing order without shifting MIDI note assignments, and link voices with choke groups.

<a id="sound"></a>

## Shape the hardware itself

![MS-XX · Forgebit · S&H Patchbay Droid](docs/images/forgebit-mvs20.png)

- **Switchable circuit revisions.** Flip between two `MS-XX` filter characters or drop `LM-V` sample playback from 35 kHz to gritty 28 kHz. On `MS-XX`, `MOD AMT` scales patchbay cables cleanly — unplug the cables and the cutoff stays put.
- **Instant MIDI layering (`MIDI PIN`).** Pin an instrument to live MIDI input, switch to another synth, and play rich stacked layers immediately — releasing notes cleanly even after unpinning.
- **`RND 2.0` smart patch design.** Randomize a single instrument within musical ranges tuned to its DSP engine while keeping tempo, volume, and circuit revision intact.
- **`VU106 Extended`.** Unlock an independent filter envelope, second sub-oscillator, voice spread, and wide BBD chorus — flip `EXT` off for the pure classic circuit.
- **`3003` built for live acid.** Pair classic 60 ms step `SLIDE` (even wrapping from slot A to slot B) with independent keyboard `MIDI GLIDE` (0–500 ms) and dual light/graphite faceplates.

<details>
<summary>All 17 instruments</summary>

- **13 Synthesizers:** `MOO-D`, `CARP 26`, `Strina`, `West 259`, `MS-XX`, `Prompt-5`, `V-Xa`, `SH-LOL`, `3003`, `XD7`, `VU106`, `X-Panda`, `HS8000`
- **4 Drum Machines:** `8008`, `9009`, `LM-V`, `HEX-V`

[Presets](presets/) · [DSP Schematics](docs/SCHEMATICS.md)

</details>

<a id="mod"></a>

## Play rhythms with the filter

![West 259 · Cockpit](docs/images/cockpit-west259.png)

1. Route a **`3+3+2`** LFO to filter cutoff, switch to **`5 IN 8`**, and sweep `PHASE`. One cycle drives the full rhythmic contour.
2. Point an ENV in **`TRANSIENT`** or **`FOLLOW`** mode at LFO depth — drive movement from live synth hits, MIDI notes, sequencer steps, **`AUDIO FLW`** (pre-master mix), or **`EXT FLW`** (isolated external input). Independent `SENS` and `SMOOTH` controls dial in anything from snappy percussion locks to liquid swells.
3. Color-coded rings and markers on knobs and faders show every active source and exact `MIN–MAX` range in real time.

![3003 · Rawbit · Signal Through Fog](docs/images/vibevos-303.png)

<a id="fx"></a>

## One rack for your synths — and your outside gear

Every channel, the **`EXT IN` bus**, and the **Master bus** each get their own draggable **6-stage FX rack**. Drop `DRIVE` after `DELAY` to crunch your echoes. Open the **`L/R`** menu on any of the **6 delay models** (including the new clean **`Digital Delay`**) for instant synced stereo pairs like `1/8` left + `1/8D` right.

![17 + MAIN · Forgebit](docs/images/forgebit-mixer.png)

Use **`MIXER → ALL / 1–9 / 10–17`** to widen strips without renumbering outputs, and mute duplicate main output when mixing individual Multi-Out stems. [Output map](docs/VST_MULTI_OUT.md)

<a id="start"></a>

## Get started & shortcuts

- **Standalone (Windows / Linux x64)** — extract and launch `VibeVolt`. Play right away on your computer keyboard (**Z–M** and **Q–P**).
- **Windows x64 VST3** — extract the `Windows-x64-VST3-Host` package, close your DAW, run `install-vst3.bat`, and rescan plugins.
- **Shortcuts:** `Shift + drag` fine adjust · `Double-click` reset · `Right-click` exact value or MOD bind · `MULTI` multi-control editing · `Ctrl+Z / Ctrl+Y` undo/redo · Global `[?]` tooltip toggle · English & Polish UI in Settings.

---

<a id="tech"></a>

## Technical Architecture & Reference

### 1. Core Stack & Signal Integrity
- **100% Native C++20 + Blend2D** — single ~8 MB `VibeVolt.vst3` binary (no WebView2, no JS runtime, zero external runtime dependencies).
- **Linear internal headroom (`+18 dBFS`)** — internal bus summing, instruments, BBD chorus, Channel/Master FX, and `XD7` DAC paths stay linear past `0 dBFS` with smooth anti-NaN/Inf rails (`safeAudioRail` / `safeFeedbackLimit`), preventing premature internal clipping before faders.
- **Signal flow:** `17 Instruments (+ EXT IN sidechain) → Per-Channel / EXT IN 6-Stage FX Rack → Mixer (17 Stereo Stems + Main Sum) → AUDIO FLW Detector → Master 6-Stage FX Rack → Main Out`.
- **6 Delay models:** Tape, Analog BBD, Oil Can, Space/Multi-tap, Modulated, and clean **`Digital Delay`** with bounded feedback and sample-accurate synced tap intervals.

### 2. Modulation & 128-Slot Macro Isolation
- **Deterministic macro ownership (`MacroSlots.h`, `MacroState.h`):** each instance provides **128 physical macro slots**, **16 LFOs**, and **16 ENVs**. Slots `1–8` expose stable DAW VST3 automation IDs; slots `9–128` run internally without shifting any legacy `vstId`. Owners are persisted across presets, undo/redo, and DAW state — importing a preset plans the full remap transactionally before touching parameters.
- **Dual envelope followers:** `EXT FLW` measures pre-FX, pre-SOLO external input RMS; `AUDIO FLW` measures the pre-Master summed mix. Both support `FOLLOW` / `TRANSIENT` modes with independent `SENS` and `SMOOTH` (`0–250 ms`).
- **Rhythmic LFO waveform math (`0` phase, 8 equal steps per cycle):**
  - **`3+3+2`:** pulses on steps `1, 4, 7` (`X..X..X.`), gaps `3, 3, 2`.
  - **`5 IN 8`:** pulses on steps `1, 3, 4, 6, 7` (`X.XX.XX.`), gaps `2, 1, 2, 1, 2`.
  - Each active pulse starts at `1` and decays as `(1 − u)²` (`u` = elapsed fraction of the step); inactive steps output `0`. `RATE`/`SYNC` sets the full 8-step cycle and `PHASE` rotates the pattern.
- **Extended note range:** on-screen keyboard and `3003` support MIDI `0–127`; `SH-LOL` steps support `1–127` (`0` = rest, `-1` = tie). Existing VST3 automation scales (`24–96`) remain intact.

### 3. Source, File Locations & Local Builds

[C++20 Source](vst3/src/) · [Preset Format](docs/PRESET_FILES.md) · [Multi-Out Map](docs/VST_MULTI_OUT.md) · [Build Workflow](.github/workflows/build-vst3.yml)

- **Settings:** `%APPDATA%\VibeVolt\userconfig.json`
- **User Presets:** `Documents\VibeVolt\presets\<instrument>\`
- **Theme Packs:** `Documents\VibeVolt\themes\packs\`

*(Note: `sync-presets.mjs` rebuilds `presets/`. Move personal files out of that directory first.)*

```bash
# 1. Regenerate embedded assets (optional after editing src/state/)
node --experimental-strip-types scripts/generate-native-assets.mjs
node --experimental-strip-types scripts/sync-presets.mjs
```

```powershell
# 2. Build Windows x64 VST3
cmake -S vst3 -B vst3/build -G "Visual Studio 17 2022" -A x64 -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=OFF
cmake --build vst3/build --config Release --target VibeVolt -j
```

```bash
# 3. Headless Linux/macOS UI Snapshot CLI & CTest
cmake -S vst3 -B build-ui -DCMAKE_BUILD_TYPE=Release -DVIBEVOLT_BUILD_VST3=OFF
cmake --build build-ui -j
./build-ui/vibevolt-ui-snapshot ./ui-snapshots
```

---

> **Authorship & AI-Generated Code:** All source code in this repository is generated entirely by AI under the direct supervision and verification of the project author. Every concept, architectural direction, feature specification, sonic critique, UX decision, and release roadmap is conceived, directed, and approved by the human project author.

Licensed under [GNU GPLv3](LICENSE). Music you create with VibeVolt can be released and sold royalty-free.
