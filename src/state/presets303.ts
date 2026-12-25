import type { SynthPreset } from './presets.ts';

// Semitones above C1. A slide belongs to the source step, including step 16.
const A = 64, S = 128, rest = 256 + 12;

const trainA = [
  A+S+16, S+23, S+28, 26, rest, rest, 19, rest,
  A+S+12, S+19, 23, rest, 18, rest, A+S+11, S+14,
];

export const basslines303: SynthPreset[] = [
  {
    name: 'Cellar Dub', category: 'Bass',
    params: { wave: 'square', bpm: 96, masterVol: .55, shuffle: .16, cutoff: .19, resonance: .32, envMod: .42,
      decay: .51, accent: .74, overdrive: .055, glideMs: 105 },
    v303Steps: [
      A+5, rest, rest, 12, S+15, 17, rest, rest,
      A+5, rest, 8, rest, A+12, rest, S+10, S+8,
    ],
    channelFx: { chainOrder: 'drive,eq,mod,delay,reverb,comp',
      delayEnabled: true, delayModel: 'memory_van_vvd', delayLink: false,
      delayTimeLSync: false, delayTimeRSync: false, delayTimeL: .46875, delayTimeR: .3125,
      delayFeedback: .42, delayMix: .24 },
  },
  {
    name: 'Phosphor Run', category: 'Arp & Seq',
    params: { wave: 'saw', bpm: 147, masterVol: .60, shuffle: .02, cutoff: .43, resonance: .89, envMod: .8,
      decay: .21, accent: .92, overdrive: .21, glideMs: 32 },
    v303Steps: [
      A+9, 9, S+16, 21, 9, A+10, 9, rest,
      A+S+9, 28, 21, 16, A+19, 10, S+12, 9,
    ],
    channelFx: { chainOrder: 'eq,drive,comp,mod,delay,reverb',
      reverbEnabled: true, reverbModel: 'spring_tank_3', reverbSize: .26, reverbDecay: .19, reverbMix: .1 },
  },
  {
    name: 'Glass Arcade', category: 'Lead',
    params: { wave: 'square', bpm: 120, masterVol: .97, shuffle: 0, cutoff: .53, resonance: .57, envMod: .36,
      decay: .66, accent: .52, overdrive: 0, glideMs: 78 },
    v303Steps: [
      A+S+26, 33, rest, 29, rest, 24, S+21, 22,
      A+26, rest, S+29, 33, rest, 31, 24, rest,
    ],
    channelFx: { chainOrder: 'drive,eq,comp,mod,delay,reverb',
      modEnabled: true, modMode: 'chorus', modRate: .23, modDepth: .35, modMix: .23,
      delayEnabled: true, delayModel: 'duck_2290', delayLink: false,
      delayTimeLSync: false, delayTimeRSync: false, delayTimeL: .375, delayTimeR: .5,
      delayFeedback: .32, delayMix: .22,
      reverbEnabled: true, reverbModel: 'plate_140', reverbSize: .5, reverbDecay: .52, reverbMix: .17 },
  },
  {
    name: 'Pocket Change', category: 'Bass',
    params: { wave: 'saw', bpm: 108, masterVol: .87, shuffle: .31, cutoff: .3, resonance: .47, envMod: .65,
      decay: .09, accent: .88, overdrive: .12, midiGlide: false },
    v303Steps: [
      A+7, rest, 19, 7, rest, S+10, 12, rest,
      7, A+19, rest, 14, rest, 10, A+5, rest,
    ],
    channelFx: { chainOrder: 'drive,eq,comp,mod,delay,reverb',
      reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: .2, reverbDecay: .14, reverbMix: .07 },
  },
  {
    name: 'Last Train Under Ice', category: 'Arp & Seq',
    params: { wave: 'saw', bpm: 84, masterVol: .95, shuffle: .06, cutoff: .27, resonance: .82, envMod: .54,
      decay: .93, accent: .63, overdrive: .08, glideMs: 180 },
    v303Steps: trainA,
    patternChainEnabled: false,
    patternSlots: [{ populated: true, label: 'A', v303Steps: trainA }],
    channelFx: { chainOrder: 'drive,eq,delay,mod,reverb,comp',
      delayEnabled: true, delayModel: 'space_vibe_201', delayLink: true,
      delayTimeLSync: false, delayTimeRSync: false, delayTimeL: .535714, delayTimeR: .535714,
      delayFeedback: .35, delayMix: .18,
      reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: .79, reverbDecay: .61, reverbMix: .27 },
  },
];
