# Circuit Models & DSP Architecture Reference

This document summarizes the electronic topologies, IC building blocks, and mathematical DSP models implemented in **VibeVolt** (`vst3/src/dsp/`).

## Global Circuit Physics & Signal Integrity

- **2× Oversampled Zero-Delay Feedback (ZDF) Filters (`vst3/src/dsp/DspFilters.h`):** Transistor ladders (`LadderFilter`, `DualLadderFilter`), dual Sallen-Key stages (`DualSallenKeyFilter`), and OTA/SSM 4-pole & state-variable stages (`OtaFourPoleFilter`, `MultimodeSvfFilter`) are solved using trapezoidal TPT/ZDF integration with 2× internal oversampling and `/fp:precise` floating-point arithmetic.
- **Real Environment Impact (`vst3/src/dsp/DspCommon.h`):** Optional ambient temperature (`0..50 °C`) and relative humidity (`10..95% RH`) simulation modeling:
  - Discrete BJT V/Oct thermal drift ($\Delta V_{BE} \approx -2\text{ mV/°C}$) and tempco mismatch (`Rev 1` unheated stages > `Rev 2` heated μA726 / CEM3340; crystal-locked digital cores `xd7` and `vp8000` have zero thermal drift).
  - Filter capacitor tempco and PCB humidity leakage shifting cutoff, damping resonance Q, altering RC envelope constants, and adding subtle mains/moisture noise floor.
- **Independent Channel Inserts & Final Master Level (`vst3/src/dsp/NativeDspHost.cpp`):** Every instrument runs through its own independent 6-stage `MasterFxRack` insert chain (Drive, Modulation, Stereo Delay, Reverb, 3-Band Console EQ, Compressor/Limiter — bypassed by default) followed by a post-FX **Final Master Level** (`0..150%`), equal-power Pan, Mute/Output switch, DSP Power-Off, and Solo feeding both the Main Mix (`Bus 0`) and isolated Multi-Out stem (`Bus 1..14`).

---

## 1. Minimooo Model V (`modelv`, 1970)
- **Oscillator Revisions:**
  - `Rev 1 (Discrete 3046)`: Unheated discrete exponential converter, organic thermal pitch drift, softer sawtooth reset transient.
  - `Rev 2 (μA726 Heated)`: Temperature-compensated transistor array, tighter tracking, crisper upper harmonics.
- **Mixer:** CP3-style differential transistor mixer with progressive asymmetric BJT saturation (`asymSat`) above linear headroom and an `Overload` indicator LED.
- **VCF:** 4-pole (24 dB/oct) transistor ladder solved with 2× O/S ZDF trapezoidal integration and per-stage `tanh(V / 2Vt)` differential pair saturation, exhibiting classic passband bass droop at high emphasis.
- **Envelopes:** Dual ADS contour generators with front-panel Decay-Release switch behavior.

## 2. VP-8000 (`vp8000`, 1997)
- **DSP Architecture (16 Voices, Virtual Analog):**
  - **HyperSaw (`OSC 1`):** 7 free-running phase-randomized sawtooth oscillators with calibrated asymmetric detune ratios, 11th-order polynomial detune response curve, center-vs-side mix law, and pitch-tracking 1-pole high-pass alias-reduction filter.
  - **Feedback Osc & Tri-Mod (`OSC 1`):** Variable-delay waveguide comb feedback loop (sync/scream harmonic textures) plus asymmetric wavefolded Triangle-Mod oscillator.
  - **OSC 2 & Cross-Mod:** PolyBLEP Saw / Variable Pulse / Triangle / Noise with Hard Sync, Balanced Ring Modulation, and linear Oscillator Cross-Modulation (`X-MOD`).
  - **Filter & FX:** Switchable 12 dB / 24 dB multimode SVF (`LPF / BPF / HPF`) with feedback saturation, dual ADSR envelopes, pitch transient envelope, Dual LFOs, Mono/Poly Unison, Tone EQ, and built-in Stereo Chorus + Delay (`1997 16-bit` vs `Clean Rack` revisions; crystal-locked digital clock).

## 3. MVS20 (`mvs20`, 1978)
- **Oscillators:** 2× VCOs (VCO1: Tri/Saw/Pulse/Noise; VCO2: Saw/Square/Pulse/Ring Mod) with octave footage and semitone-calibrated `PITCH` / `DETUNE`.
- **Dual Filters (HPF + LPF):**
  - `Rev 1 (Discrete V35)`: Transistor Sallen-Key 6 dB/oct HPF + 12 dB/oct LPF with asymmetrical soft diode feedback clipping and aggressive self-oscillation.
  - `Rev 2 (LM13600 OTA)`: OTA cascaded filter with dual anti-parallel clipping diodes in the feedback loop, cleaner passband, and brighter resonance.
- **Semi-Modular Patchbay:** Interactive node-to-node patch routing (`MG Tri/Sq -> Freq/Total/LPF/HPF`, `EG1 -> Freq/Cutoff`, `Kbd CV -> Filter`, `S&H`, `Noise -> Ext/VCA`, `VCO2 Pitch`, `Ring Mod`) + Momentary trigger button.

## 4. Profit-5 (`profit5`, 1978)
- **Voice Architecture:** 5-voice base polyphony / 10-voice stereo Unison stack (`MONO` stack or `POLY` detuned pairs + `UNISON DETUNE`), 2× PolyBLEP VCOs/voice with Hard Sync, PWM, Portamento Glide, and Poly-Mod (`Filter Env + Osc B -> Osc A Freq / Osc A PW / Filter Cutoff`).
- **Revisions:**
  - `Rev 2 (SSM2040)`: Darker, warmer 4-pole OTA ladder with louder triangle wave, fuzzy saturation in resonance, and per-voice analog drift.
  - `Rev 3 (CEM3320 / CEM3340)`: Brighter, tighter 4-pole filter with buffered feedback path, bass compensation, and crisper hard-sync tracking.

## 5. Vuno-106 (`vuno106`, 1984)
- **DCO:** Phase-locked digital clock resetting analog ramp integrator with PolyBLEP flip-flop Sub-oscillator (-1 oct square), PWM square, noise, and 12-voice Mono/Poly Unison.
- **HPF & VCF:** 4-position HPF (`Vuno-106` position 0 engages the `~105 Hz` `+3 dB/+5 dB` low-shelf bass boost; positions `2` & `3` apply `225 Hz` & `680 Hz` HPFs) feeding an **IR3109** 4-pole OTA LPF with BA662 resonance compensation.
- **BBD Stereo Chorus:** Dual **MN3009** Bucket Brigade Delay emulation (`Mode I`: `0.513 Hz`, `Mode II`: `0.863 Hz`, `Mode I+II`: `9.75 Hz`) with ~6.8 kHz anti-aliasing lowpass filtering and switchable clock hiss.
- **Revisions:** `Vuno-106 (+3dB HPF)` vs `Vuno-60 (Hot IR3109)`.

## 6. OV-Xa (`ovxa`, 1980)
- **Voice Architecture:** 8-voice base / 16-voice stereo pool supporting Mono/Poly Unison + `UNISON DETUNE`, per-voice analog pan spread, PolyBLEP Pulse/Saw VCOs, and per-voice pitch/CEM3320 cutoff tolerance drift.
- **Filter Revisions:**
  - `OV-Xa 12dB (CEM SVF)`: 12 dB/oct state-variable CEM3320 wiring for classic 80s brass.
  - `OV-Xa 24dB`: Deep 4-pole 24 dB/oct lowpass slope for wide pads.
  - `Discrete 12dB SVF`: Discrete 2-pole State-Variable Filter with continuous `LP ↔ Notch ↔ HP` `MORPH` and `BP` mode.

## 7. SH LOL (`shlol`, 1982)
- **VCO:** CEM3340-style core with PolyBLEP Saw & PWM Pulse plus **CD4013 phase-locked flip-flop Sub-oscillator** (`-1 oct` square / `-2 oct` square / `-2 oct` 25% pulse) and white noise.
- **VCF:** IR3109 24 dB/oct LPF with TR2 phase-splitter output-level resonance compensation and anti-parallel diode feedback clipping.
- **Revisions:** `Stock 1982` vs `NovaMod (Sub→VCF FM)`.
- **Sequencer / Arpeggiator:** 16-step note sequencer supporting `TIE` / `REST`, `RND`, `±ST`, `±OCT`, `REC`, plus `UP / DOWN / U/D` arpeggiator.

## 8. Yahaha XD7 (`xd7`, 1983)
- **YM21280 (OPS) & YM21290 (EGS) Digital FM Core:**
  - 16-voice polyphonic, 6-operator phase modulation across all 32 silicon ROM algorithms (visual 4×4 topology selector).
  - 4096-entry Log-Sine ROM, logarithmic envelope scaling, Keyboard Rate Scaling (KSR), and operator self-feedback with Tomisawa 2-sample anti-hunting averaging filter.
  - BA9221 12-bit mantissa + 3-bit shift-register companding DAC quantization and 16 kHz Sallen-Key reconstruction lowpass filter.
- **Revisions:** `Mk I (BA9221 12-bit DAC)` vs `Mk II (16-bit Clean DAC)` (crystal-locked clock; zero thermal drift).

## 9. CARP 2600 (`carp2600`, 1971)
- **Oscillators:** 3× discrete VCOs (`VCO1` Audio/LF Saw/Sq/Pulse, `VCO2` with Hard Sync + PWM + ADSR FM, `VCO3` Audio/LF dual-purpose sub/LFO/S&H clock).
- **Pre-Filter Modules:** Balanced Diode Ring Modulator (`VCO1 × VCO2`), White/Pink Noise, Stepped **Sample & Hold**, and 5-channel input mixer.
- **VCF Revisions:** `Rev 1 (4012 Ladder)` (thick 24 dB/oct potted ladder) vs `Rev 2 (4072 Filter)` (tighter 24 dB/oct with ~11.8 kHz upper rolloff).
- **Envelopes & Spring Tank:** Dual Envelope Generators (RC Exponential ADSR + 4020 Linear AR) + built-in 3-spring dispersive mechanical reverb tank.

## 10. X-Panda (`xpanda`, 1984)
- **Voice Architecture:** 6-voice (`X-Panda 6-Voice Classic`) or 12-voice (`Vatrix-12 12-Voice Spread`) polyphonic analog synthesizer.
- **Oscillators & Filter:** 2× CEM3374 VCOs with Linear FM feeding a 15-mode CEM3372 pole-mixing filter (`LP1–LP4`, `HP1–HP3`, `BP2/BP4`, `Notch`, `Phase`, hybrid combinations).
- **Modulation:** 6-slot internal modulation matrix with multi-stage envelopes, LFOs, and ramp generators.

## 11. 808 (`d808`, 1980)
- **100% Analog Circuit Models (Bridged-T Resonators + Bilinear-Transformed Filter Bank):**
  - **BD / SD / Toms / Congas / RS / CL:** Tuned Bridged-T resonators, C16 retrigger pitch-sigh, fast pitch-sweep transient, diode shaping, and 2-stage ~2.2 kHz Sallen-Key HPF snappy snare noise.
  - **CP:** `1050 Hz` (`Q = 2.6`) bandpass-filtered noise modulated by a 3-pulse 10.2 ms sawtooth burst envelope + reverb tail + diode clipping.
  - **CB / CY / OH / CH:** 6-oscillator Schmitt-trigger metallic network (`[205.3, 304.4, 369.6, 522.7, 540.0, 800.0]` Hz at `47.98%` duty cycle with PolyBLEP) driving dual `3440 Hz` & `7100 Hz` 3rd-order BPFs, triple Sallen-Key HPFs, Dual-Band Swing VCAs, and Q23 OH choke.

## 12. 909 (`d909`, 1983)
- **Hybrid Analog + Variable-Clock 6-bit ZOH PCM + M5218 Reconstruction Filters:**
  - **Analog:** Triangle-core VCO with asymmetric diode shaper + Bridged-T click pulse for Bass Drum; dual triangle VCOs + filtered snappy noise for Snare; dual-mode Toms + stick attack; 3× Bridged-T Rimshot; Clap.
  - **6-bit PCM → Zero-Order Hold R-2R DAC → BA662 OTA VCA → M5218 HPF/LPF:** Variable-clock stepped ZOH playback (32 / 40 kHz nominal), seamless tail loop on Crash/Ride, asymmetric OTA envelope shaping, and op-amp reconstruction filtering.

## 13. LeanDrum LM-V (`leandrum`, 1982)
- **8-bit CCITT μ-Law EPROM + AM6070 ZOH + Hardware CEM3320 / 4558 Topology:**
  - All 15 voices synthesized via 4-layer physical acoustic modeling (Bessel membrane modes, 1.4 ms delayed snare wires, 8-person studio handclap, baked 1982 dry-booth early reflections + console preamp saturation) quantized into 8-bit CCITT μ-law EPROM banks (`LM-V 35 kHz` vs `LM-V1 28 kHz`).
  - **Authentic 1982 Signal Split:** Stepped **AM6070 Zero-Order Hold (ZOH)** feeds a **4-pole `CEM3320` LPF (24 dB/oct, ~30 ms attack CV pulse)** strictly on Bass, Toms, and Conga, while Snare, Sidestick, Clap, Cowbell, Cabasa, Tambourine, and Cymbals bypass `CEM3320` through direct `4558` op-amp paths.
  - **Shared Hat EPROM + `U37 LM556 / U91 CEM3360 VCA`:** Smooth analog choke of `OH` by `CH`.

## 14. Lemons VDS-V (`vdsv`, 1981)
- **Base Hardware Mode (`EXT: OFF`, Bit-Exact Bypass):** 7 classic hexagonal drum cards (`BASS`, `SNARE`, `TOM 1–3`, `HI-HAT`, `CYMBAL`) with Triangle VCO + bidirectional pitch bend, SSM2044 4-pole filter, `555` metallic clock + 2732 EPROM table, Click/Bell transient, and `PSU SAG`.
- **Dynamic 16-Pad Pool + `EXTENDED` Engine:** Expands up to 16 preallocated RT-safe pads (`p8–p16`) with 6 extended DSP blocks: `Tone / Metallic Alloy & FM` (including 24-mode coupled B20 Bronze cymbals, 24-mode conical China, and 6-Osc CMOS XOR), `Noise, Snare Wire & Wash`, `Transient & Exciter` (3-partial Ride Bell, 4-hit studio Clap), `SSM2044 / SVF Filter (up to 21.8 kHz) & EQ`, `Drive + Drive Bias + Punch + Bit/Clock + Width`, and `Articulation` (`Choke G1–G4`, `Attack`, `Exp/Punch/Gated`, `Flam/Drag/Roll`, `Vel→Timbre`, `Humanize`).

## 15. Amina · Strina V (`strina`, 1974)
- **Divide-Down Core:** 12-TOG (top-octave generator) master clock divided down across 7 octaves (`C2–C8`), phase wrap at `128.0`, band-limited PolyBLEP divide-down waveforms, and 48+ note polyphony.
- **Per-Stop Formant Networks:** 6 dedicated analog formant filter networks — `Violin`, `Viola`, `Trumpet`, `Horn`, `Cello`, `Contra Bass` (16' / 8' / 4' registrations).
- **Bass Section:** Authentic monophonic `SPLIT C2–G3` (lowest-note priority on the lower 20 keys) with a 1-click `FULL RANGE` toggle; the Bass section bypasses the ensemble (clean mono center).
- **Triple-BBD Ensemble:** 100% wet, 3-phase (120°) dual-LFO (`0.60 Hz + 6.0 Hz`) chorus with a 2-pole `~6.2 kHz` reconstruction LPF.
- **Vocal Choir (VP-33V):** 3 parallel formant banks (`Aah → Eeh → Ooh`); switchable Paraphonic / Polyphonic gating; 6-stage analog allpass Phaser.

## 16. Bucha · West 259 (`wc259`, 1975)
- **Complex Oscillator:** West-Coast principal wave morph (`Sine → Tri → Saw → Square`) plus a dedicated Modulation Oscillator (`TRACK / AUDIO / LO`).
- **Wavefolder:** 2× oversampled 5/7-stage analog diode wavefolder with `TIMBRE` + `SYMMETRY` DC bias and a live curve preview.
- **Modulation:** Thru-Zero Linear FM, AM / Ring Mod, and `MOD → TIMBRE` routing.
- **Vactrol Low-Pass Gate (CdS `292`):** `BOTH / LPF / VCA` modes, `FAST / MED / SLOW` time constants, dual-time-constant woody tail, and `STRIKE`.
- **Function Generators & Random:** Dual Function Generators (`F1` / `F2` with `LOOP`) and a Fluctuating / Quantized Random Source (`0 Hz` true stop).
