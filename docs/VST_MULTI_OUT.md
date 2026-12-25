# Multi-Out Studio Bus & Native C++20 VST3 Routing Architecture

**VibeVolt** isolates every instrument on its own dedicated stereo output bus (`Bus 1..17`, `OUT 1-2` through `OUT 33-34`) alongside the summed studio master mix (`Bus 0`, `Main Stereo Mix`) inside the single-binary native C++20 **`VibeVolt.vst3`** plugin.

## Stereo Bus Map (`NativeDspHost::processMultiBus`)

| Output Index | Channels (DAW Pairs) | Instrument ID | Instrument Name | Signal Chain |
| :--- | :--- | :--- | :--- | :--- |
| **Bus 0** | `OUT MAIN (1-2)` | `master` | **Main Stereo Mix** | Sum of enabled & unmuted stems (`Bus 1..17`) -> Global Studio FX Rack |
| **Bus 1** | `OUT 1-2` | `modelv` | MOO-D | Instrument DSP -> Ch.1 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 2** | `OUT 3-4` | `vp8000` | HS8000 | Instrument DSP -> Ch.2 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 3** | `OUT 5-6` | `mvs20` | MS-XX | Instrument DSP -> Ch.3 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 4** | `OUT 7-8` | `profit5` | Prompt-5 | Instrument DSP -> Ch.4 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 5** | `OUT 9-10` | `vuno106` | VU106 | Instrument DSP -> Ch.5 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 6** | `OUT 11-12` | `ovxa` | V-Xa | Instrument DSP -> Ch.6 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 7** | `OUT 13-14` | `shlol` | SH-LOL | Instrument DSP -> Ch.7 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 8** | `OUT 15-16` | `xd7` | Yahaha XD7 | Instrument DSP -> Ch.8 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 9** | `OUT 17-18` | `carp2600` | CARP 26 | Instrument DSP -> Ch.9 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 10** | `OUT 19-20` | `d808` | 808 | Instrument DSP -> Ch.10 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 11** | `OUT 21-22` | `d909` | 909 | Instrument DSP -> Ch.11 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 12** | `OUT 23-24` | `leandrum` | LeanDrum LM-V | Instrument DSP -> Ch.12 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 13** | `OUT 25-26` | `xpanda` | X-Panda | Instrument DSP -> Ch.13 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 14** | `OUT 27-28` | `vdsv` | Lemons HEX-V | Instrument DSP -> Ch.14 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 15** | `OUT 29-30` | `strina` | Amina · Strina | Instrument DSP -> Ch.15 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 16** | `OUT 31-32` | `wc259` | Booklet · West 259 | Instrument DSP -> Ch.16 FX Insert -> Final Master Level -> Pan -> Stem Out |
| **Bus 17** | `OUT 33-34` | `v303` | 3003 | Instrument DSP -> Ch.17 FX Insert -> Final Master Level -> Pan -> Stem Out |

## Signal Flow Per Instrument Channel

```text
[Synth / Drum Core (C++20)]
       │
       ▼
[Independent Channel FX Rack]  (Drive → Modulation → Stereo Delay → Reverb → Console EQ → Bus Comp)
       │
       ▼
[Final Master Level (0..150%) & Equal-Power Pan]
       │
       ├──► outputs[busIndex] (Dedicated DAW Mixer Stem: OUT 1-2 .. OUT 33-34)
       │
       └──► (if dspEnabled && outputEnabled && !otherSolo) ──► Bus 0 Sum ──► [Global Master FX Rack] ──► outputs[0]
```

## Native `VibeVolt.vst3` Routing Notes

- **18 Stereo Buses (36 Audio Channels):** `VibeVolt.vst3` declares 1 Main Stereo Mix bus (`Bus 0`) plus 17 auxiliary stereo stem buses (`Bus 1..17`) with fixed 128-bit VST3 UIDs (`vst3/src/VibeVoltUIDs.h`).
- **Physical DSP Power-Off:** Disabling a channel's DSP power releases the instrument instance, emits exact `0.0` on its stem bus, and uses `0%` CPU.
- **Zero-Allocation RT Audio Path:** All 18 stereo buses are processed sample-accurately in C++20 (`/fp:precise`) with zero heap allocations inside `processMultiBus`.
