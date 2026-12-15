# VibeVolt — Native C++20 Vintage Synth & Drum Machine VST3 Studio

> **Language / Język:** **English** · [Polski (`README.pl.md`)](README.pl.md)

An open-source, 100% **native C++20 + Blend2D VST3 studio** combining **16 vintage-modeled synthesizers and drum machines**, **37 circuit-modeled FX processors** (independently on all 16 channels and on the master bus), a **16-channel Multi-Out mixer (17 stereo pairs, OUT 1–32)**, **463 factory presets** in a single flat `.vgpreset` folder (plus drop-in external `.vgpreset` packs), and **1500 deterministic VST3 automation parameters** (100% backward compatible with all 1333 v26–v39 parameter IDs) — compiled into a single standalone `VibeVolt.vst3` binary (~8 MB) with zero WebView2, zero JavaScript runtime, and zero external runtime dependencies.

> **Authorship & AI-Generated Code:** All source code in this repository is generated entirely by AI under the direct supervision and verification of the project author. Every concept, architectural direction, feature specification, sonic critique, UX decision, and release roadmap is conceived, directed, and approved by the human project author.

![VibeVolt — Obsidian Studio PBR theme on Vuno-106 with translucent LED under-glow MIN–MAX modulation](docs/images/vibevolt-obsidian3d.png)

---

## Highlights (v44.2)

- **Internal Headroom Audit, MVS20 Patchbay Depth, LeanDrum Center & Global MOD Isolation (`v44.2`):** Replaced internal `-1.7 dBFS` `softLimit` bottlenecks across all 16 instruments, BBD chorus, Channel/Master FX, and mixer summing with linear `+18 dBFS` headroom (`XD7` DAC now stays linear above 0 dBFS instead of hard-clamping); scoped MVS20 `MOD AMT` strictly to patchbay cables so it no longer shifts unpatched filter cutoff; centered `LeanDrum LM-V` default voice panning at `PAN 0`; and isolated `MOD` Macros (expanded to 24 slots), LFOs, and ENVs per instrument across preset loads, quick-bind, and `CURRENT INSTRUMENT` scope.

- **Master Bus Gating, 808 Cymbal Split, Drum Self-Cut & MOD Polish (`v44.1`):** Fixed inactive Aux Multi-Out stem buses leaking dry audio past Master FX & Master Fader, cleaned compressor saturation below 0 dBFS, separated `808 CY` with a dedicated 2.65 kHz mid-band + `TONE` crossfade distinct from `OH`, added clean hardware-faithful self-cut retrigger on `808` & `VDS-V`, matched `MOD` `MIN/MAX` knob arcs 1:1 with DSP, added inline renaming for `LFO` & `ENV` cards, and simplified Stereo Delay sync to a single `BPM`/`MS` button.

- **Master FX/Compressors, BPM Sync & Preset Calibration (`v44.0`):** Fixed Master FX & Compressor threshold curves (VCA/Opto/FET), enforced `-inf` dB hard mute on Master fader, defaulted Stereo Delay to linked BPM sync, added explicit `BPM`/`HZ` and `L·BP`/`R·BP` toggles + floating drag card in Signal Chain, renamed `MIXER 16` -> `MIXER`, removed `'R'` randomization shortcut, and calibrated `masterVol` across all 468 factory presets.

- **Analog Character & 3D Theme (`v43.9`):** Fixed `Strina` paraphonic note-to-note release tail, added manual `-50..150C` `REAL ENV` temperature entry, refined `RND 2.0` category bounds, added modular `Circuit Artifacts` (`OV-Xa`, `Vuno-106`, `Strina`, `Profit-5`), added the `Render 3D Test` theme pack, tamed `MVS20` preset modulation, and added 5 new presets including 4-slot `A–D` patterns (**468** total).

- **Audio & Workflow Polish (`v43.8`):** Added `Drive` RMS auto-gain compensation, `XD7` & `Strina` polyphony headroom before DAC/`softLimit`, `XD7` retrigger fix, `VDSV` stereo-center pan fix, and `Main Out Master` fader fix on FX bypass. Separated `CHARACTER` macro per instrument, added inline hover preset tag picker + marquee scrolling for long preset names, stateful `QoL Links` (DAW/MIDI sync), compact `RND 2.0` default, and 7 curated replacement presets + reworked `Island Steelpan` & `Cyberpunk FM Arpeggio` (**463** total).
- **Preset Browser, MOD workflow & 13 new presets (`v43.7`):** Split preset search from save controls; added live search by preset name/category/tag/pack, one-click color filters, full-name hover cards, and fixed right-click preset tagging and the folder button's instrument-subfolder action. Updated the `RND` mode control to a compact theme-accented toggle, aligned the MOD scope switch with the theme widget language, added dragging the active velocity dead-zone band as a range, and made smart `XD7` randomization keep at least one audible carrier per algorithm. Added two transient hits and two fast leads for `XD7`, a CEM hit and two unison leads for `X-Panda`, brass hit/lead pairs for `Profit-5` and `VP-8000`, plus a `SH LOL` stab and a `West 259` vactrol hit (**463 factory presets total**).

- **Fast Wins — Batches 1+2 (`v43.6`):** Mixer **`SOLO`** now also mutes the per-instrument Multi-Out stems (`OUT 1–32`) instead of only ducking them; the **`MOD`** drawer is now **always compact** (the `CMP/WIDE` toggle was removed) and its route-scope control is a **neutral, unlabelled toggle** next to a plain `MODE: CURRENT INSTRUMENT | GLOBAL` text label (no colored highlight); the two `LO CUT` / `HI CUT` velocity controls are replaced by a single **`DEAD-ZONE LOW–HIGH`** range slider with draggable edges inside the `VELOCITY` card; and a first pass of `XD7` patch fixes (`E.Piano 2` low-register bass buzz, `Church Organ` summed-carrier headroom/interference, `Solid FM Bass` attack pulse, `Crystal FM Lead` level + `Shimmer` balance, `Deep Space Glass Pad` immediate onset, `Island Wood Marimba` & `Cyberpunk Arpeggio` remakes) plus an honest `X-Panda` preset rename (`LP2 Warm Analog Poly`, formerly "E-Piano"). **Batch 3:** colored **preset color-tags** (dots drawn **right after the name** + an 8-color picker opened by **right-clicking a preset row**, persisted in `userconfig.json`), a **`RND` / `RND 2.0`** mode switch (full random vs smart musical ranges), new multi-slot **`A–D` pattern** presets with Pattern Chain (`SH LOL` + 4 drum machines), **musically coherent `A→B→C→D` chains** (A = base groove → B = layer → C = build → D = fill), a reworked **`Cyberpunk FM Arpeggio`**, and new aggressive **leads** (`XD7` ×4, `X-Panda` ×2). The **`XD7` polyphony normalization and the `QoL (DAW LINK)` parameters were reverted** (core-change caution / stateless-knob bug) and are queued for a later, modular one-step-revertable iteration (see DevDoc).
- **68 New Factory Presets (`439` at `v43.5`), `XD7` Velocity/Slap Bass/Organ Fixes, Linear Velocity Default & Reverb Engine Upgrades (`v43.5`):**
  - **68 Curated New Factory Presets Across All 16 Instruments (`439` at `v43.5`):** Expanded every instrument with deliberate, mix-ready patches (`+12` on `XD7` → `45` total, `+4` each on all 11 other synths, `+3` each on all 4 drum machines).
  - **`XD7` Dynamics & Patch Overhaul:** Fixed per-operator `velSens` across all `XD7` presets so carriers and fixed-timbre operators stay constant while expressive modulators respond cleanly, remade `SLAP FM BASS (80s Pop)` from scratch (clean Algorithm 5 punch without aliasing), and boosted `CHURCH ORGAN 16+8+4` to full level with zero velocity drop.
  - **Linear Velocity Default & `CURRENT INSTRUMENT` Scope:** All factory presets now default to a `Linear` velocity curve (user-selectable in the `MOD` drawer and wired to both `voiceAmp` and `XD7` operators); renamed the pinned `MOD` drawer scope button to `CURRENT INSTRUMENT | GLOBAL`.
  - **Reverb & EQ Engine Fixes:** Registered `Ambient Space`, `Gated 80s`, and `Clean Neutral EQ` in the parameter registry, added a real 80s gated reverb noise-gate envelope on `Gated 80s`, boosted `ShimmerVerb` +12/+24st presence, and switched reverb mix to a true 0–100% dry/wet crossfade.
- **Graphical `MOD` Velocity Curves & Dead-Zones, `FX Rack` Upgrades (`Clean Neutral EQ`, `Ambient Space` & `Gated 80s`, Comp ON/OFF), Pinned `MOD` Scope & Theme Polish (`v43.4`):**
  - **Controllable `MOD` Velocity Curves & Dead-Zones:** Added an interactive Velocity transfer curve graph (`LIN / SOFT / HARD / S-CRV / DEEP`) with `LO CUT` & `HI CUT` dead-zones inside the `MOD` `VELOCITY` card, wired via `VELOCITY -> <inst>.voiceAmp` on expressive melodic presets (100% controllable & toggleable in `MOD`), plus stuck MIDI note fix, `FX Rack` sidebar navigation fix, and reorganized `West 259` `DUAL FUNCTION` 2×4 grid.
  - **`FX Rack` & `MOD` Upgrades:** Added `Clean Neutral EQ` (4th Console EQ model), `Compressor & Limiter` Top Bar ON/OFF toggle, 2 new Reverbs (`Ambient Space` & `Gated 80s`, 7 total), and a pinned `THIS SYNTH | GLOBAL` route-scope toggle in the `MOD` drawer header.
  - **Theme Polish & 6 New Presets (`371` Total):** Shortened all theme names (`Titanium`, `Matrix LED`, `Pixel Term`…), machined `Titanium` optical drum triggers, thicker 2px-snapped `Pixel Term` font + uniform-octave keybed + modulation range indicator, minimalist `Matrix LED` keybed & continuous-to-cap fader lights, and 6 new factory presets across `Profit-5`, `Vuno-106`, and `Strina V`.
- **Searchable `MOD` `DEST` Picker, `FX Rack` `<` `>` & True A/B `BYPASS`, TopBar Hover Volume, `Cyber Matrix LED` Keybed, `Strina V` `GLIDE` & 12 New Leads (`v43.3`):**
  - **Searchable & Categorized `MOD` `DEST` Picker:** Live keyboard search (`Type to filter...`) + instant category filter tabs (`SYNTH | FX | MOD | MIX | OTHER | ALL`) make finding any modulation destination effortless instead of scrolling hundreds of flat entries.
  - **`FX Rack` `<` / `>` Model Arrows & True A/B `BYPASS` Toggle:** Added prev/next `<` `>` arrows beside every FX module model dropdown (Drive, Modulation, Stereo Delay, Reverb, Console EQ, Compressor) and converted `DRY / BYPASS` into a true non-destructive A/B `BYPASS` toggle with an instrument-colored status LED (LMB toggles bypass preserving all settings; RMB resets rack).
  - **TopBar Speaker Hover Channel Volume:** Clicking the speaker icon on any active instrument chip toggles Mute/Unmute, while hovering opens a compact channel-volume fader popover linked directly to the Mixer 16 channel gain (with mouse-wheel support).
  - **`Cyber Matrix LED` Keybed & `Cryo Glass Lab` Tinted Fader Caps:** Redesigned `Cyber Matrix LED` keybed with segmented LED ladder bars adopting each instrument's colorscheme (`accent` / `accent2`), and made `Cryo Glass Lab` crystal fader caps inherit each fader's own light color.
  - **`Strina V` `GLIDE` & 12 Aggressive Fast-Attack Leads (`365` Factory Presets):** Added smooth portamento `GLIDE` to `Strina V` (`0%` = pure 1974 divide-down bypass) and 12 new aggressive fast-attack Lead presets across `XD7` (6) and `X-Panda` (6).
- **`Pixel Terminal` Redesign, Bespoke Theme Keybeds & `Lemons VDS-V` Pads, Smooth 60 FPS `MOD` & Profit-5 `-5 OCT` (`v43.2`):**
  - **`Pixel Terminal` (formerly `BIOS / Pixel-Grid`):** Refined dark-slate terminal palette (`#090C12` background) that preserves every instrument's distinct colorscheme, replaces continuous knob arcs with clean spaced 13-dot `2×2 px` rings, snaps `3270` font sizes strictly to the 2 px grid, and renders 100% stepped pixel-art `Lemons VDS-V` hex pads and pixel drum sequencer controls.
  - **3 Distinct Bespoke Keybeds & `Cryo Glass Lab` VDS-V Pads:** Unique hardware keybeds for **`Pixel Terminal`** (flat `2×2 px` pixel grid), **`Cryo Glass Lab`** (frosted arctic glass white keys + sapphire black keys), and **`Cyber Matrix LED`** (dark obsidian keys with cyan/magenta LED outlines), plus frosted 3D sapphire hex pads and glass drum sequencer keys for `Cryo Glass Lab`.
  - **Smooth 60 FPS `MOD` Indicators, Theme-Driven Typography & Profit-5 `-5 OCT`:** Fixed `MOD` drawer LFO/ENV indicator stutter in silence/soft tails, removed the manual Typography selector so each theme enforces its native font (`Dosis`, `3270`, `JetBrains Mono`, `Space Grotesk`), and renamed Profit-5 `LO FRQ` to **`-5 OCT`** matching its exact `2^-5` DSP divider.
- **New Themes (`Cryo Glass Lab 3D` & `Pixel Terminal`), Embedded SIL OFL Fonts & FX Rack Top Bar ON/OFF (`v43.1`):**
  - **`Cryo Glass Lab` (3D PBR):** Frosted arctic sapphire-glass 3D dials with Fresnel rim refraction, brushed cryo-alloy faders, frosted substrate texture, and embedded **`Dosis`** (SIL OFL) typography.
  - **FX Rack Top Bar ON/OFF Toggle:** Click anywhere on the top bar of Drive, Modulation, Stereo Delay, or Reverb to toggle the module ON/OFF consistently across every theme, freeing extra horizontal space for model dropdowns.
- **Critical DSP, Tuning & Transport Upgrades (`v43.0`):**
  - **Wide Pitch Bend (> ±200 cents):** Added configurable Pitch Bend Range (`±2 | ±7 | ±12 | ±24 | ±48 st`) in **Settings -> AUDIO & TUNING** (saved in `userconfig.json`), full MIDI RPN `0,0` (`CC 101 / 100 / 6`) support, and VST3 `kNoteExpressionValueEvent` (`kTuningTypeID`, ±120 st) support.
  - **Immediate Hard-Kill TopBar `STOP` Button:** Stops all sequencers, kills all melodic synth and drum machine voices, clears internal synth BBD/chorus/delay/spring buffers, and instantly clears channel FX and global Reverb/Delay tails to exact `0.0` silence.
  - **DSP Bug Fixes (`Strina V`, `West 259`, `ModWheel`):** Eliminated `Strina V` post-release paraphonic volume pulse, calibrated `West 259` startup loudness (`-31.3 dB` RMS) with smooth tail fade-out (zero post-release crackling), and removed unintended hardcoded ModWheel vibrato/S&H drift across 10 synths while isolating ModWheel cleanly on instrument switch.
  - **Upgraded `Lemons VDS-V EXTENDED` Acoustic B20 Cymbal Engine:** Replaced aliased oscillators in the bronze/china generator with band-limited chaotic FM bronze plate modes, 3-band acoustic wash, and pitch-tracking body HPF, paired with **5×16 = 80 realistic acoustic studio cymbal audition variants** (`Ride`, `Splash`, `China`, `Crash`, `Open HH`) and a rebuilt **zero-saturation, deep-tom** `Hex Metal Annihilator (4-Bar)` kit.
- **New Flagship Theme `Chroma Studio 3D`, Selectable Mod Indicators & Global UX Polish (`v43.0`):**
  - **`Chroma Studio 3D`:** Brand-new stimulating pro-grade PBR theme with 100% new 2×2 SSAA sprites — 12-facet chamfered platinum-ceramic dials (zero knob black hole), dual-bevel frosted-platinum roof-prism fader caps, flush glass-matte architectural buttons, semantic chromatic card spines & top hairlines, and zero bloat (all existing themes preserved untouched).
  - **Selectable Modulation Indicator Styles (`AUTO | A: SLOT | B: TICKS | C: DUAL-EDGE`):** Choose between Centered Optical Slot (Option A), Backlit Scale Ticks (Option B), and Dual-Edge CNC Slot Glow (Option C) globally across knobs and faders in **Settings -> THEMES & APPEARANCE**.
  - **Global UX & Layout Refinements:** Added TopBar `<` / `>` prev/next instrument arrows, global mouse-attached live patch cable preview in `MVS-20` (with RMB / `Esc` cancel), removed the dark knob circular "black hole" on `Titanium OLED 3D`, and fixed dense layout spacing on `X-Panda`, `VP-8000`, and `FX Rack`.
- **Flat Single-Folder Presets, `INIT` on All 16 Instruments & Expanded Library (`v43.0`):**
  - **Single Flat `presets/` Folder:** All presets now live in one flat `Documents/VibeVolt/presets/` folder (instrument ownership declared inside each `.vgpreset` JSON `"instrument"` field, with transparent legacy subfolder and multi-instrument pack support).
  - **353 Factory Presets:** Added clean `INIT` presets for all 16 instruments, complex evolving pads across synths, and 8+ new non-piano `XD7` FM sounds (bass, bowed strings, brass fanfare, acid lead, choir drone, synthwave poly, kalimba).

### Previous Highlights (`v42.0`)

- **`MOD` Dynamic Modulation Engine & Reorganized Drawer (`v42.0`):**
  - **Global LFOs (`lfo1..16`) & Envelopes (`env1..16`):** 8 waveform shapes, DAW tempo sync, **Audio-Rate AM (`0.5–240 Hz`)** with 32-sample sub-block slicing, retrigger, bipolar/unipolar modes, 5 ENV trigger modes (`MIDI`, `FOLLOW`, `TRANSIENT`, `PAD`, `STEP`), and full **Modulator-modulates-Modulator** routing (`mod.lfo*.rate/depth`, `mod.env*.depth/attack/decay/release`) with live telemetry.
  - **Structured Subsections & Flexible Layout:** Categorized tabs (**`ALL | CTRL & MACROS | LFO | ENV | ANALOG`**), compact card toggle (`CMP` / `WIDE`), drag-to-reorder handles (`::`), top-edge grid chevron switching between 1-row horizontal scroll and multi-row vertical grid, right-click **`+ LFO`** / **`+ ENV`** menu shortcuts, and per-synth **`REAL ENV`** moved into **`MOD -> ANALOG`** (OFF by default with `0.0` drift; active per-instrument only on analog synths).
- **Symmetric Centered Optical Modulation, Borderless Glossy OLED Screens & `Titanium OLED 3D` Theme (`v42.0`):**
  - **Symmetric Centered Optical Slot Modulation:** Vertical and horizontal faders feature 100% symmetrical scale ticks and a crisp centered optical range filament inside the dark mechanical slot — invisible when unmodulated, and cleanly illuminating `[MIN, MAX]` with a razor-sharp live position marker when active (never obscuring the fader cap). Knobs use a single thin, crisp outer range arc without chunky tabs or heavy bloom.
  - **Borderless Glossy OLED Displays & Full Per-Control Custom Theme Hooks:** True display screens (`XD7` 6-OP LCD, Algorithm topology, Live EG Curve, scopes, Dual-Deck visualizers) use recessed borderless sapphire-glass OLED styling (leaving Preset Picker, dropdowns, and parameter readouts clean matte), and custom theme packs now support per-control images (`knobImage`, `faderCapImage`, `faderTrackImage`, `switchOnImage`, `switchOffImage`, `buttonImage`, `oledFrameImage`).
  - **New Flagship Theme — `Titanium OLED 3D`:** Dark micro-blasted titanium and carbon-graphite chassis with 18-flute CNC knobs, sculpted concave Titanium console fader caps, pixel-exact recessed titanium keycaps with horizontal LED slits, and vivid optical LED accents (all previous built-in themes and the default theme preserved unchanged).
- **`Vuno-106 EXTENDED` (First Drop), `-9.0 dB` Default Volume + Cubic dB Taper & 4-Bar Metal Drum Presets (`v42.0`):**
  - **`Vuno-106 EXTENDED`:** Strictly bit-exact bypass (`maxDiff == 0.0`) when `EXT: OFF`, adding 4 toggleable modules when enabled: **Dedicated Filter ADSR**, **DCO Fatness & Glide** (Sub-2 octave, Voice Spread, Glide), **Filter Drive & Bass Compensation**, and **Extended BBD Chorus** (Mix & Stereo Width), complete with a `BASIC (QUICK)` column and `[X]` / `Esc` close.
  - **Calibrated `-9.0 dB` Startup & Perceptual Cubic dB Volume Taper:** All 16 channels start cleanly at `-9.0 dB` headroom, and top-bar, Mixer 16, and Master Output faders use a perceptual cubic dB curve (`-9.0 dB` at `~62%`, `0.0 dB` at `~87%`) for smooth, natural gain adjustment.
  - **4-Slot (`A–D`) Metal Drum Presets:** Multi-bar chained factory presets (`Iron Thrash Assault (4-Bar)` on `LeanDrum LM-V` and `Hex Metal Annihilator (4-Bar)` on `Lemons VDS-V`) populating all four pattern slots `A–D` with Pattern Chain enabled (306 factory presets total).
- **Pitch Bend ±2 st, Calibrated dB Gain Staging, MVS-20 Patchbay & Theme Engine Polish (`v41.6`):** Unified ±2 semitone (200 ct) Pitch Bend with deadzone & per-instrument isolation, zero stuck MIDI notes on instrument switch, internal `-9.0 dB` bus headroom (nominal `0.0 dB` instrument masters + `dB` readouts on all volume controls), MVS-20 click-pair toggle/unplug patchbay (clean `ENV`/`LFO` labels, subtle wire sway), `West-259` theme override + Sun/Moon toggle, prominent slider macro ranges, `Cyber Matrix LED` button & typography polish, recursive custom theme pack discovery, and click-outside `MACROS` collapse.
- **Sample-Accurate DSP Pattern Chain, Per-Voice Velocity Amp & Unified External Preset Packs (`v41.5`):**
  - **DSP-Thread Pattern Chain (`A–D`):** Pattern Chain execution for `Lemons VDS-V`, `808`, `909`, `LeanDrum LM-V`, and `SH LOL` now runs sample-accurately on the audio thread (zero RT allocations), switching slots right on the `15 → 0` bar wrap before step `0` triggers — eliminating step-0 bleed across `A→B` boundaries and working reliably even with the editor closed or during offline DAW renders.
  - **Polyphonic Per-Voice `Voice Amp` (`VELOCITY` Card):** Dedicated per-voice amplitude sensitivity target in the `VELOCITY` card across all 12 melodic synthesizers (default off on vintage classics for 1:1 preset fidelity), enabling quiet and loud notes inside the same chord without affecting already-held voices.
  - **Unified `.vgpreset` Format & External Preset Packs:** Baked-in and external presets share the exact same `.vgpreset` schema; `Documents/VibeVolt/presets/` is scanned recursively (supporting multi-instrument drop-in packs) and merged seamlessly into the Preset Picker with icon-only **Folder** and **Refresh** buttons + auto-refresh on open.
  - **Universal Windows Installer (`install-vst3.bat`):** Uses `$env:CommonProgramFiles\VST3` (with clean UAC elevation verification and user-folder fallback) and automatically creates missing `Documents\VibeVolt\presets` and `Documents\VibeVolt\themes\packs` directories.
- **Reorderable FX Signal Chain, Per-Preset Channel FX, TopBar Seq Pause & 19 Curated Bonus Presets (`v41.4`):**
  - **Real-Time 6-Stage FX Signal Chain (`MasterFxRack` + `FX RACK`):** Reorder `DRIVE`, `MOD`, `DELAY`, `REVERB`, `EQ`, and `COMP` live per channel and on `MASTER MIX` with zero RT allocations via a compact drag-and-drop **Signal Chain bar** above the fixed FX Rack panels (plus 1-click `RST`).
  - **Per-Instrument `channelFx` Saved Inside Presets:** Saving and loading presets now preserves the instrument's full Channel FX state and custom Signal Chain order cleanly (with automatic dry reset on preset switch to prevent FX bleed).
  - **19 Deliberate Curated Bonus Presets (304 Factory Presets Total):** Hand-crafted, distinct patches across all melodic synths showcasing creative Signal Chains (including 4 brand-new `X-Panda` Leads: `CEM Saw Soloist`, `Formant Talk Lead`, `Shoegaze Fuzz Lead` with `REVERB → DRIVE`, and `Acid Notch Screamer`).
  - **TopBar Sequencer Pause / Play (`||` / `▶`):** Active TopBar pills for sequencer instruments (`SH LOL`, `D-808`, `D-909`, `LeanDrum LM-V`, `Lemons VDS-V`) now include a direct Pause/Play toggle next to Mute and Kill (`[X]`).
- **Pitch Wheel Fix, `Strina V` Split/Bass Fix, Dual-Concentric Knob Modulation & Custom Macro HSV Colors (`v41.3`):**
  - **VST3 `IMidiMapping` Pitch Wheel & Mod Wheel:** Implemented `IMidiMapping::getMidiControllerAssignment()` (`kPitchBend` + `kCtrlModWheel` on internal non-automatable IDs, preserving all 1500 VST3 parameter IDs) and unified `NativeDspHost::pitchBend()` across all active melodic synths.
  - **`Strina V` `SPLIT` Switch & Always-Active `CONTRA` / `CELLO`:** Fixed `strina.bassSplit` scope typo (`"instrument"`) so `SPLIT C2–G3` ↔ `FULL RANGE` toggles cleanly, and unlocked `CONTRA` (16') & `CELLO` (8') so raising either stop always sounds even when `BASS` is at `0%`.
  - **Style 2 Dual-Concentric Knob Channels & Always-Visible Colored Source Dots:** Knobs now render active value on the inner track and `MIN–MAX` modulation on a separate outer concentric LED channel (zero collision even on 1 macro), with colored source micro-dots always displayed below the label on knobs and faders.
  - **Minimalist Macro HSV Color Picker + `RND` & Multi-Macro Range Setting:** Every Macro (`1–8`) has a custom saved LED color editable via a compact **HSV square + Hue spectrum + `#HEX` + `RND`** popup in `MACROS`; `Themes & Appearance` adds **`MULTI-MACRO RANGE (2+ SOURCES)`** letting you switch between **`WHITE LED + DOTS`** and **`SPLIT COLORS (1/N)`** (`1/2`, `1/3`, `1/4`…).
- **PBR UI Polish, Translucent LED Under-Glow `MIN–MAX` Modulators & `Monolith Matte` (`v41.2`):**
  - **Translucent LED Under-Glow `MIN–MAX` Range (Knobs & Faders):** Replaced solid opaque modulation bars with a soft, naturally diffusing translucent under-glow sitting **underneath** the main value fill/arc with automatic contrast color selection (warm amber-gold on blue/cyan controls, ice-cyan on warm/crimson controls) plus crisp `MIN` / `MAX` boundary lines so the slider or knob value is never obscured.
  - **Clean Knob Pointers & Fixed `MVS20` Geometry:** Removed the colored tip dot from machined PBR knob pointers (keeping the clean hover accent rim & highlighted pointer needle) and tightened PBR knob socket margins + `MVS20` card padding so knobs never overlap headers or panel borders.
  - **Curated Theme Gallery & New `Monolith Matte` Theme:** Added the universal minimalist **`Monolith Matte`** PBR theme (calm brushed monochrome dark slate with color reserved for active focus points), renamed PBR packs honestly (`Obsidian Studio`, `Satin Gunmetal`, `PBR` badge), and retired redundant `Phosphor CRT` & old `Obsidian Studio` with automatic settings migration.
- **True Baked-In PBR Sprite Engine (`v41.1`):**
  - **2×2 Supersampled Procedurally Ray-Shaded PBR Hardware Sprites (`PbrSpriteBank`):** Per-pixel heightfield normal-mapped CNC knobs (anisotropic radial brushed-metal bowtie sheen, 45° specular chamfer, dark knurled skirt, and real separable Gaussian downward cast shadows), sculpted concave fader caps, countersunk Allen hex socket screws, and seamless 512×256 directional brushed anodized steel/titanium plates — strictly instance-owned (zero static Blend2D objects).
  - **Three Distinct Opt-In PBR Finishes (`Monolith Matte`, `Obsidian Studio` & `Satin Gunmetal`):** **`Monolith Matte`** for calm studio minimalism; **`Obsidian Studio`** pairing brushed charcoal-obsidian steel with **bold anodized color-zone header banners**; **`Satin Gunmetal`** pairing bright brushed titanium-gunmetal chassis with warm anodized bronze double-bevel recessed wells and **raw CNC brushed silver aluminum knobs**.
- **3D PBR Hybrid UI Layer, Centered In-Track `MIN–MAX` Modulators, Categorized Settings & 1:1 1974 `Strina V` (`v41`):**
  - **Redesigned Centered In-Track `MIN–MAX` Modulation Indicators (All Themes):** Replaced side-floating bars with a luminous centered axis band **inside every vertical and horizontal fader slot** featuring crisp symmetrical `MIN` / `MAX` end-bars and a live position pip, plus tight concentric knob modulation arcs with sharp radial `MIN` / `MAX` end-ticks.
  - **Categorized Settings, High-Impact Theme Gallery & `Master Tuning (A4)`:** Clean 4-category Settings popover (`THEMES` hero card opening a visual 2-column Theme Gallery with `3D` badges, `INTERFACE`, `AUDIO & TUNING`, and `LIBRARY`) plus persistent **`Master Tuning (A4: 415.0 – 465.0 Hz)`** with `432 / 440 / 442 Hz` quick presets applied lock-free across all melodic synths and saved in `userconfig.json`.
  - **1:1 1974 `Amina · Strina V` Circuit Overhaul:** Fixed TOG divide-down phase wrap (`128.0`) across all 7 octaves (`C2–C8`), added band-limited PolyBLEP divide-down waveforms and **6 dedicated per-stop analog formant filter networks** (`Violin`, `Viola`, `Trumpet`, `Horn`, `Cello`, `Contra Bass`), rebuilt the Bass section to authentic 1974 **`SPLIT C2–G3`** (monophonic lowest-note priority on the lower 20 keys) with 1-click **`FULL RANGE`** toggle and non-silent standalone `BASS` slider, and calibrated the **100% wet (`0%` dry) `0.60 Hz + 6.0 Hz` Triple-BBD ensemble** (`6.2 kHz` reconstruction LPF, bypassed by Bass).
- **Stability, Authentic 200-Series Layout, Per-Preset Macros & Auto-Saving Sequencer Slots (`v40.1`):**
  - **Rock-Solid DAW Project Reload & Plugin Update Lifecycle:** Isolated Win32 window-class registration to the plugin DLL's own `HINSTANCE` with reference-counted `UnregisterClassW` and removed static Blend2D object destructors so unloading, reloading DAW projects, or upgrading `VibeVolt.vst3` never crashes the host.
  - **Authentic 1975 200-Series `Bucha · West 259` Redesign:** Brushed aluminum 4-column modular skiff (`259 MODULATION OSC` | `259 PRINCIPAL · TIMBRE` | `292 LOW-PASS GATE` | `281 DUAL FUNCTION` / `266 UNCERTAINTY`) with walnut side cheeks, corner screws, and color-coded 200-series knob accents.
  - **Full Long-Tail Decay & Rock-Steady Activity Telemetry:** Switching presets cleanly resets hanging voices (`resetVoices`); extended DSP sleep hysteresis (`3.0 s` continuous silence) and Reverb/Delay tail budgeting preserve lush long tails without premature gating, while `650 ms` UI activity hold eliminates top-bar indicator flicker on low-frequency waveforms.
  - **Strict Per-Preset Macros & Real `ms / s` Envelopes:** Macros belong exclusively to each preset (never bleeding across presets or displaying empty slots unless added via `+ ADD MACRO`); every ADSR, Ramp, Lag, Hold, and Delay envelope across all instruments displays calibrated time units (`ms / s`).
  - **Auto-Saving `A–D` Sequencer Slots (`SH LOL` & All 4 Drum Machines):** Every step edit auto-saves live to the active slot so switching `A/B/C/D` never loses work; green/dim LEDs show Pattern Chain membership (`1x / OFF`), and right-clicking any slot opens an explicit menu (**Toggle ON/OFF in Chain**, **1x / 2x / 4x bars**, **Swap with A–D**, **Copy to A–D**, **Clear**).
- **Two Brand-New Circuit-Faithful Instruments (16 Channels / 17 Stereo VST3 Multi-Out Buses):**
  - **`Amina · Strina V` (1974):** Divide-down 12-TOG **String Machine & Vocal Choir Ensemble** with 48+ polyphony, 6 dedicated per-stop analog formant stops (`Contra 16'`, `Cello 8'`, `Viola 8'`, `Violin 4'`, `Trumpet 8'`, `Horn 16'`), authentic `SPLIT C2–G3` (mono lowest-note) / `FULL RANGE` Bass section bypassing chorus, VP-33V 3-band parallel formant Vocal Choir (`Aah → Eeh → Ooh`), switchable Paraphonic/Polyphonic gating, 100% wet 3-phase (120°) dual-LFO (`0.60 Hz + 6.0 Hz`) **Triple-BBD Stereo Ensemble**, and 6-stage analog allpass Phaser + **16 curated presets**.
  - **`Bucha · West 259` (1975):** **West-Coast Complex Oscillator** with continuous Principal wave morph (`Sine → Tri → Saw → Square`), **2× oversampled 5/7-stage analog diode Wavefolder** (`TIMBRE` + `SYMMETRY` DC bias + live curve preview), dedicated Modulation Oscillator (`TRACK / AUDIO / LO`) with **Thru-Zero Linear FM**, AM/Ring Mod, and `MOD → TIMBRE`, organic **CdS Vactrol Low-Pass Gate** (`BOTH / LPF / VCA`, `FAST / MED / SLOW`, dual-time-constant woody tail & `STRIKE`), Dual Function Generators (`F1` / `F2` with `LOOP`), and Fluctuating/Quantized Random Source (`0 Hz` true stop) + **16 curated presets**.
- **Deep Rework of `X-Panda`:**
  - Authentic per-stage `CEM3372` OTA saturation and bass-retaining resonance across all **15 analog pole-mix filter modes** (`lp4` through `notch_lp1`).
  - Expanded from 6 to a **10-Slot Modulation Matrix** (`1–5 | 6–10` bank switcher) with **14 sources** (adding **Tracking Generator**, **Lag Processor**, and **Ramp 2**) and **16 destinations** (`VCO1/2 LVL`, `NOISE`, `LFO2 RT`, `FLT ENV`), 6-curve non-linear **Tracking Generator** (`LIN / EXP / S-CRV / BELL / INV-V / STEP`), selectable **Lag Source**, and **18 flagship presets**.
- **Calibrated `-9.0 dB` Master Headroom (`-dB` Scale) & Cleaner Pro Typography:**
  - Every instrument's master volume slider/knob runs on a calibrated logarithmic **`-dB` headroom scale** (`-inf` → **`-9.0 dB` default** → `0.0 dB` → `+6.0 dB`), matching modern flagship studio synths so patches sit cleanly in a mix with zero harsh clipping, while **Mixer 16** channel gains stay at clean `100%` linear unity.
  - Enlarged, crisp readable typography across all knobs, faders, switches, selectors, and section headers; hardware IC/chip designations moved out of visible faceplates into clean hover tooltips (`FILTER`, `CHORUS & UNISON`, `OSCILLATOR`, `MIXER`).
- **100% Native C++20 DSP Engine (Zero QuickJS / WebView2):**
  - ~**160 ms** plugin load time, **0.1–2.0%** RT CPU usage, zero heap allocations on the audio thread (`processMultiBus`), strict `/fp:precise` arithmetic.
  - **Sample-accurate MIDI sub-block slicing** and zero click cooldown (`WM_LBUTTONDBLCLK` routed straight to pads and keys).
  - **Physical DSP Power-Off (`[X]`) + Auto-Wake:** unloading an unused instrument releases its DSP state, outputs exact `0.0`, and consumes **0% CPU**; incoming MIDI or keyboard play automatically wakes the synth with live UI sync and full Macro/ModWheel route restoration.
- **DSP Stability, Pro-Plugin 2.5D UI, Full Undo/Redo & Live Sequencer Workflow (v35–v39):**
  - Pure `0%` LFO stop (`0 Hz`, zero phantom vibrato/drift when `REAL ENV: OFF`), authentic `Vuno-106` `IR3109` + `MN3009` Chorus `I/II/I+II`, 5 flagship built-in themes (`Obsidian Studio`, `Bakelite 1974`, `Silver Hi-Fi`, `Phosphor CRT`, `Cyber Matrix LED`), **`Ctrl+Z`/`Ctrl+Y`** full UI+DSP Undo/Redo, **`ALL`/`STOP`**, momentary **`REP`**, auto-saving **`A–D`** sequence slots + **`CHN`** Pattern Chain, **`MULTI`** marquee, and **1333/1333 deterministic legacy VST3 parameter IDs** preserved cleanly inside **1500 total v40 parameters**.

---

## All 16 Instruments & Hardware Revisions

### Melodic Synthesizers (12)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **Minimooo Model V** | 1970 | `Rev 1 (Discrete 3046)` / `Rev 2 (μA726 Heated)` | 3× PolyBLEP VCO, nonlinear CP3 mixer, 2× oversampled ZDF 24 dB/oct transistor ladder | 19 |
| **CARP 2600** | 1971 | `Rev 1 (4012 Ladder)` / `Rev 2 (4072 Filter)` | Semi-modular 3× VCO console, Ring Mod, Sample & Hold, 4012/4072 VCF, spring reverb tank | 18 |
| **Amina · Strina V** | 1974 | `Strina 1974 (Triple-BBD)` / `VP-33V Vocal Choir` | Divide-down 12-TOG 48+ polyphony strings, 6 stops, 3-formant vocal choir, 3-phase Triple-BBD Ensemble, 6-stage Phaser | 16 |
| **Bucha · West 259** | 1975 | `259 Classic (Vactrol LPG)` / `259 Hot (7-Stage Fold)` | Complex Oscillator, Thru-Zero Linear FM, 2× OS 5/7-stage diode Wavefolder, CdS Vactrol LPG, Dual Func Gens, Random Source | 16 |
| **MVS20** | 1978 | `Rev 1 (Discrete V35)` / `Rev 2 (LM13600 OTA)` | Dual Sallen-Key HPF + LPF, interactive cable Patchbay, Momentary trigger | 19 |
| **Profit-5** | 1978 | `Rev 2 (SSM2040)` / `Rev 3 (CEM3320/3340)` | 5 voices, Poly-Mod matrix, Hard Sync, Mono/Poly Unison | 19 |
| **OV-Xa** | 1980 | `OV-Xa 12dB (CEM SVF)` / `OV-Xa 24dB` / `Discrete 12dB SVF` | 8 voices, CEM3320 / Discrete SVF with continuous `MORPH` & `BP`, 6-wave LFO, per-voice pan, Unison | 19 |
| **SH LOL** | 1982 | `Stock 1982` / `NovaMod (Sub→VCF FM)` | CEM3340 + Sub-oscillator (`-1/-2 oct`), IR3109, Arpeggiator & 16-step sequencer (`TIE`/`REST`, `RND`, `±ST`, `±OCT`, `REC`) | 19 |
| **Yahaha XD7** | 1983 | `Mk I (BA9221 12-bit DAC)` / `Mk II (16-bit Clean DAC)` | 16 voices, 6-operator FM, all 32 YM21280 algorithms (visual 4×4 picker), Tomisawa feedback | 17 |
| **Vuno-106** | 1984 | `Vuno-106 (+3dB HPF)` / `Vuno-60 (Hot IR3109)` | 6-voice DCO, IR3109 OTA filter, post-VCA 4-pos HPF, MN3009 analog BBD stereo Chorus (`I`, `II`, `I+II`) | 19 |
| **X-Panda** | 1984 | `X-Panda (6-Voice Classic)` / `Vatrix-12 (12-Voice Spread)` | 2× CEM3374 Linear FM, 15-mode CEM3372 OTA pole-mix VCF, 10-slot Matrix, 6-curve Tracking Gen, Dual Ramps, Lag Processor | 18 |
| **VP-8000** | 1997 | `VP-8000 (1997 16-bit)` / `VP-8080 (Clean Rack)` | HyperSaw (7× Saw), Feedback Oscillator, 12/24 dB multimode SVF, built-in Chorus & Delay | 18 |

### Drum Machines (4)

| Instrument | Year | Switchable Circuit Revisions | DSP Architecture | Presets |
|---|---:|---|---|---:|
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analog Bridged-T resonators + 6-oscillator metallic network, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Up to **16 adaptive pads** (drag-reorder + Choke G1–G4), 1981 circuit + **`EXTENDED`** (`BASIC` + 6 blocks, 24-mode B20/China cymbals), **1:1 MIDI Learn**, `PSU SAG`, 5×16 Cymbal Workshops | 21 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Acoustic 8-bit CCITT μ-law EPROMs, **AM6070 ZOH**, **4-pole `CEM3320` w/ ~30 ms attack CV** (BD/Toms/Conga), Choke G1–G4, 1:1 MIDI | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analog BD/SD/Toms/RS/CP + 6-bit ZOH PCM cymbals/hats, Choke G1–G4, 1:1 MIDI, 16-step sequencer | 16 |

Total: **285 factory presets** (embedded inside the binary and synced as `.vgpreset` files in [`presets/`](presets/)).

---

## Studio FX Rack — 34 Circuit-Modeled Processors (Master + 16× Channel FX)

The 6-slot FX rack runs both as a **Global Master FX Rack** and **independently on every one of the 16 channels** — automatically following the active instrument selected in the main selector, with an **`INSTRUMENT · <NAME>` | `MASTER (MIX)`** segmented toggle right in the FX Rack header:

| FX Slot | Circuit Models | Highlights |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (2nd-order SVF gyrators `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** on analog stages, built-in pre-gain **Boost (`0 / +12 / +24 dB`, wheel ±2 dB)**, continuous `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` on Master & all 16 channels |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Exact Hz-calibrated `RATE` (`0.06–6.60 Hz`) + optional tempo sync (`SYNC` to host BPM) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Independent L/R times + **`LINK` L/R** + `L·S` / `R·S` BPM Sync, ~14 ms smooth time slew, **Ping-Pong**, dynamic Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-band studio tonal shaping |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + live scope view |

![Studio FX Rack — Reorderable 6-stage Signal Chain, INSTRUMENT/MASTER header toggle, and TopBar Sequencer Pause](docs/images/vibevolt-fx-rack.png)

---

## Interface Gallery

| Bucha · West 259 (1975 200-Series Aluminum Skiff) | X-Panda (Scrollable 10-Slot Matrix with ON/OFF + Tracking Gen) |
|---|---|
| ![Bucha West 259](docs/images/vibevolt-wc259.png) | ![X-Panda](docs/images/vibevolt-xpanda.png) |

| Lemons VDS-V — `EXTENDED` Deck (`BASIC` + 6 blocks + `[X]`) | Mixer 16 (Multi-Out OUT 1–32 + Physical DSP Power-Off) |
|---|---|
| ![Lemons VDS-V EXTENDED](docs/images/vibevolt-vdsv-extended.png) | ![Mixer 16](docs/images/vibevolt-mixer16.png) |

---

## Installing the VST3 Plugin (Windows x64)

1. Download the latest **`VibeVolt-v41.6-Windows-x64-VST3-Host`** artifact from the **Actions** tab ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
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
- **Sequencers (`808`, `909`, `LM-V`, `VDS-V`, `SH LOL`):** drag across steps to paint on/off; hold **`REP`** to repeat live (right-click cycles `1/2/4/8` steps); **`A B C D`** auto-saving sequence slots (LMB switches slots without losing edits; green/dim LED shows Chain status; RMB opens the slot menu for Chain ON/OFF, `1x/2x/4x` bars, Swap A–D, Copy A–D, and Clear; wheel sets **`CHN`** chain bars `0–8`); TopBar **`ALL` / `STOP`** launches/stops all DSP-active sequencers in phase.
- **Drum Choke Groups (`808`, `909`, `LM-V`, `VDS-V`):** right-click any drum voice/pad to assign `Choke: OFF / G1–G4` (4 ms click-free fade-out).
- **Lemons VDS-V:** `+ PAD` clones or adds from templates (up to 16 pads); **drag-and-drop pads** to reorder while keeping stable ID & 1:1 MIDI note; **right-click on a pad** for MIDI Learn, Choke Group, rename, `DRUM/METAL`, duplicate, and delete; `EXTENDED ▸` closes via **`[X]`** / `Esc`.
- **Settings (gear icon):** `ENGLISH (DEFAULT)` / `POLSKI (PL)` language selector, Theme A/B, compact unlimited theme dropdown (**5 flagship built-in hardware-styled themes** + custom disk packs), UI scale `75–150%`, font mode, instrument selector position, `REAL ENV`, **`HOST STOP = PANIC`**, and scrollable version history (`v40.1 · CHANGES`).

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
