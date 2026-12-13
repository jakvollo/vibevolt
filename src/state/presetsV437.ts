import type { SynthPreset, PresetCategory } from './presets.ts';

interface XdOpSpec {
  ratio: number;
  level: number;
  detune?: number;
  velSens?: number;
  r: [number, number, number, number];
  l: [number, number, number, number];
}

function xdPatch(
  name: string,
  category: PresetCategory,
  algorithm: number,
  feedback: number,
  masterVol: number,
  ops: [XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec],
): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision: 'mk2_16bit', algorithm, feedback, masterVol,
    lfoSpeed: 24, lfoPmd: 0, lfoAmd: 0, lfoWave: 'tri',
  };
  ops.forEach((op, i) => {
    const k = `op${i + 1}`;
    params[`${k}.on`] = true;
    params[`${k}.ratio`] = op.ratio;
    params[`${k}.level`] = op.level;
    params[`${k}.detune`] = op.detune ?? 0;
    params[`${k}.velSens`] = op.velSens ?? 0;
    params[`${k}.r1`] = op.r[0]; params[`${k}.r2`] = op.r[1];
    params[`${k}.r3`] = op.r[2]; params[`${k}.r4`] = op.r[3];
    params[`${k}.l1`] = op.l[0]; params[`${k}.l2`] = op.l[1];
    params[`${k}.l3`] = op.l[2]; params[`${k}.l4`] = op.l[3];
  });
  return { name, category, params };
}

const hold = (level: number, rate = 99): XdOpSpec => ({
  ratio: 1, level, velSens: 0, r: [rate, 85, 75, 70], l: [99, 92, 88, 0],
});
const mod = (ratio: number, level: number, decay = 24): XdOpSpec => ({
  ratio, level, velSens: 5, r: [99, 58, 36, 64], l: [99, decay, 0, 0],
});

export const V437_PRESETS: Record<string, SynthPreset[]> = {
  xd7: [
    xdPatch('Tokyo Neon Electric Grand', 'Keys & Bells', 5, 3, 0.72, [
      { ratio: 1, level: 96, velSens: 0, r: [99, 44, 24, 58], l: [99, 74, 34, 0] },
      { ratio: 2, level: 74, velSens: 5, r: [99, 60, 38, 64], l: [99, 32, 0, 0] },
      { ratio: 1, detune: 3, level: 90, velSens: 0, r: [99, 48, 28, 60], l: [99, 68, 24, 0] },
      { ratio: 14, level: 62, velSens: 6, r: [99, 86, 68, 76], l: [99, 12, 0, 0] },
      { ratio: 1, detune: -3, level: 84, velSens: 0, r: [99, 52, 30, 62], l: [99, 62, 18, 0] },
      { ratio: 3, level: 68, velSens: 4, r: [99, 66, 44, 68], l: [99, 26, 0, 0] },
    ]),
    xdPatch('Obsidian Sub Bass', 'Bass', 5, 3, 0.70, [
      { ratio: 0.5, level: 98, velSens: 0, r: [94, 48, 28, 56], l: [99, 80, 48, 0] },
      { ratio: 1, level: 78, velSens: 4, r: [94, 62, 42, 64], l: [99, 28, 0, 0] },
      { ratio: 1, detune: 2, level: 88, velSens: 0, r: [94, 52, 32, 58], l: [99, 66, 20, 0] },
      { ratio: 2, level: 68, velSens: 5, r: [94, 68, 46, 66], l: [99, 18, 0, 0] },
      { ratio: 0.5, detune: -2, level: 80, velSens: 0, r: [94, 54, 34, 58], l: [99, 60, 14, 0] },
      { ratio: 3, level: 54, velSens: 5, r: [94, 74, 52, 70], l: [99, 10, 0, 0] },
    ]),
    xdPatch('Shatter Clavinet', 'Keys & Bells', 7, 5, 0.72, [
      { ratio: 1, level: 96, velSens: 0, r: [99, 54, 34, 66], l: [99, 64, 0, 0] },
      { ratio: 3, level: 82, velSens: 5, r: [99, 68, 46, 70], l: [99, 26, 0, 0] },
      { ratio: 1, detune: 4, level: 90, velSens: 0, r: [99, 58, 38, 66], l: [99, 58, 0, 0] },
      { ratio: 5, level: 72, velSens: 6, r: [99, 76, 54, 72], l: [99, 14, 0, 0] },
      { ratio: 2, level: 82, velSens: 0, r: [99, 60, 40, 68], l: [99, 50, 0, 0] },
      { ratio: 7, level: 64, velSens: 6, r: [99, 82, 60, 76], l: [99, 8, 0, 0] },
    ]),
    xdPatch('Solaris Choir Pad', 'Pad', 19, 3, 0.68, [
      { ratio: 1, detune: -3, level: 94, velSens: 0, r: [42, 22, 18, 28], l: [99, 90, 82, 0] },
      { ratio: 2, detune: 3, level: 66, velSens: 2, r: [40, 26, 20, 30], l: [92, 68, 44, 0] },
      { ratio: 1, detune: 4, level: 90, velSens: 0, r: [38, 24, 18, 28], l: [99, 86, 78, 0] },
      { ratio: 3, detune: -2, level: 58, velSens: 3, r: [36, 28, 22, 32], l: [88, 60, 32, 0] },
      { ratio: 2, detune: 5, level: 78, velSens: 0, r: [34, 24, 18, 26], l: [94, 80, 68, 0] },
      { ratio: 4, level: 52, velSens: 3, r: [32, 30, 24, 34], l: [84, 52, 22, 0] },
    ]),
  ],
  xpanda: [
    {
      name: 'CEM Hammer Stab', category: 'SFX & Perc',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.18,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.28, vco1Level: 0.92,
        vco2Pitch: 7, vco2Fine: 0.02, vco2Saw: true, vco2Pulse: false, vco2Level: 0.48,
        fmAmt: 0.12, fmDest: 'vco1', filterMode: 'lp4', cutoff: 0.76, resonance: 0.18,
        fltEnvAmt: 0.82, kbdTrack: 0.45,
        env1Attack: 0.001, env1Decay: 0.22, env1Sustain: 0.08, env1Release: 0.16,
        env2Attack: 0.001, env2Decay: 0.24, env2Sustain: 0.12, env2Release: 0.18,
        glide: 0, masterVol: 0.66,
      },
    },
    {
      name: 'Prism Saw Lead', category: 'Lead',
      params: {
        polyMode: 'unison', panSpread: 0.42, unisonDetune: 0.24,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: false, vco1Level: 0.78,
        vco2Pitch: 0, vco2Fine: 0.13, vco2Saw: true, vco2Pulse: true, vco2Pw: 0.36, vco2Level: 0.72,
        fmAmt: 0.08, fmDest: 'vco1', filterMode: 'lp4', cutoff: 0.54, resonance: 0.28,
        fltEnvAmt: 0.48, kbdTrack: 0.72,
        env1Attack: 0.001, env1Decay: 0.48, env1Sustain: 0.42, env1Release: 0.26,
        env2Attack: 0.001, env2Decay: 0.36, env2Sustain: 0.62, env2Release: 0.24,
        glide: 0.04, masterVol: 0.64,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.24, max: 0.88, depth: 0.28 },
      ],
    },
    {
      name: 'CEM Twin Bloom Lead', category: 'Lead',
      params: {
        polyMode: 'unison', panSpread: 0.34, unisonDetune: 0.18,
        vco1Pitch: 0, vco1Saw: true, vco1Level: 0.78,
        vco2Pitch: 0, vco2Fine: 0.08, vco2Tri: true, vco2Saw: true, vco2Level: 0.56,
        fmAmt: 0.12, fmDest: 'vco1', filterMode: 'lp2', cutoff: 0.62, resonance: 0.24,
        fltEnvAmt: 0.36, kbdTrack: 0.68,
        env1Attack: 0.001, env1Decay: 0.54, env1Sustain: 0.5, env1Release: 0.32,
        env2Attack: 0.001, env2Decay: 0.42, env2Sustain: 0.72, env2Release: 0.3,
        glide: 0.08, masterVol: 0.62,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.2, max: 0.84, depth: 0.25 },
      ],
    },
  ],
  profit5: [
    {
      name: 'Bright Brass Punch', category: 'Brass & Poly',
      params: {
        revision: 'rev3_cem3320', oscASaw: true, oscAPulse: true, oscBPulse: true, oscBPw: 0.34,
        oscAFreq: 0, oscBFreq: 0, oscBFine: 0.08, oscALevel: 0.72, oscBLevel: 0.64,
        cutoff: 0.48, resonance: 0.24, fltEnvAmt: 0.74, kbdTrack: true,
        fltAttack: 0.001, fltDecay: 0.28, fltSustain: 0.16, fltRelease: 0.18,
        ampAttack: 0.001, ampDecay: 0.34, ampSustain: 0.22, ampRelease: 0.2,
        masterVol: 0.66,
      },
    },
    {
      name: 'Razor Bright Lead', category: 'Lead',
      params: {
        revision: 'rev3_cem3320', oscASaw: true, oscAPulse: false, oscBFreq: 0, oscBFine: 0.16,
        oscBSaw: true, oscBPulse: true, oscBPw: 0.38, oscALevel: 0.72, oscBLevel: 0.68,
        cutoff: 0.62, resonance: 0.26, fltEnvAmt: 0.46, kbdTrack: true,
        fltAttack: 0.001, fltDecay: 0.46, fltSustain: 0.38, fltRelease: 0.24,
        ampAttack: 0.001, ampDecay: 0.52, ampSustain: 0.62, ampRelease: 0.28,
        masterVol: 0.64,
      },
    },
  ],
  vp8000: [
    {
      name: 'Orbit Brass Impact', category: 'SFX & Perc',
      params: {
        osc1Wave: 'saw', osc1Ctrl1: 0.72, osc1Ctrl2: 0.58, osc2Wave: 'square', osc2Range: 7,
        osc2Fine: 0.08, osc2Pw: 0.38, osc2Sync: true, ringMod: true,
        cutoff: 0.68, resonance: 0.18, fltEnvAmt: 0.72, keyFollow: 0.48,
        fltAttack: 0.001, fltDecay: 0.24, fltSustain: 0.08, fltRelease: 0.16,
        ampAttack: 0.001, ampDecay: 0.3, ampSustain: 0.16, ampRelease: 0.18,
        chorusMix: 0.12, masterVol: 0.62,
      },
    },
    {
      name: 'Aurora Glass Lead', category: 'Lead',
      params: {
        osc1Wave: 'tri_mod', osc1Ctrl1: 0.64, osc1Ctrl2: 0.68, osc2Wave: 'saw', osc2Range: 0,
        osc2Fine: 0.12, osc2Pw: 0.46, ringMod: false, filterType: 'lpf', slope24: true,
        cutoff: 0.58, resonance: 0.22, fltEnvAmt: 0.3, keyFollow: 0.7,
        fltAttack: 0.001, fltDecay: 0.5, fltSustain: 0.44, fltRelease: 0.3,
        ampAttack: 0.001, ampDecay: 0.54, ampSustain: 0.7, ampRelease: 0.34,
        chorusMix: 0.24, masterVol: 0.62,
      },
    },
  ],
  shlol: [
    {
      name: 'Voltage Snap Stab', category: 'SFX & Perc',
      params: {
        range: '8', vcoWave: 'saw', pulseLevel: 0.68, sawLevel: 0.78, subLevel: 0.34,
        cutoff: 0.68, resonance: 0.2, envAmt: 0.82, kbdTrack: 0.42,
        attack: 0.001, decay: 0.2, sustain: 0.06, release: 0.14, vcaMode: 'env',
        arpMode: 'off', masterVol: 0.62,
      },
    },
  ],
  wc259: [
    {
      name: 'Vactrol Snap Hit', category: 'SFX & Perc',
      params: {
        revision: 'wc259_1975', polyMode: 'poly', waveMorph: 0.1, foldTimbre: 0.72,
        foldSymmetry: 0.42, subLevel: 0.08, modMode: 'track', modWave: 'sine',
        modCoarse: 7, modFine: 0.04, fmIndex: 0.18, amAmt: 0.02, modToFold: 0.18,
        lpgMode: 'both', lpgSpeed: 'fast', lpgOffset: 0, lpgRes: 0.18, lpgDecay: 0.22,
        strikeAmt: 0.88, f1Attack: 0.001, f1Decay: 0.18, f1Curve: 0.76, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.16, f2Loop: false, f2ToFold: 0.3, f2ToFm: 0.12,
        f2ToPitch: 0.02, rndRate: 0, rndSmooth: 0.5, rndToFold: 0, rndToPitch: 0,
        masterVol: 0.66,
      },
    },
  ],
  vuno106: [
    {
      name: 'Midnight Juno Pluck', category: 'Arp & Seq',
      params: {
        dcoSaw: true, dcoPulse: true, dcoPwm: 0.34, dcoSub: 0.42, dcoNoise: 0.0,
        hpf: 1, cutoff: 0.48, resonance: 0.24, envAmt: 0.62, kbdTrack: 0.60,
        attack: 0.002, decay: 0.28, sustain: 0.14, release: 0.22,
        chorusMode: 'i', masterVol: 0.70,
      },
    },
  ],
  mvs20: [
    {
      name: 'Korgy Acid Squelch', category: 'Bass',
      params: {
        vco1Wave: 'saw', vco2Wave: 'square', vco2Pitch: 0, vco1Level: 0.90, vco2Level: 0.65,
        hpfCutoff: 0.18, hpfPeak: 0.22, lpfCutoff: 0.34, lpfPeak: 0.62,
        eg2Rev: 0.68, attack: 0.002, decay: 0.26, sustain: 0.16, release: 0.14,
        masterVol: 0.68,
      },
    },
  ],
  ovxa: [
    {
      name: 'Silk Brass Ensemble', category: 'Brass & Poly',
      params: {
        polyMode: 'poly', osc1Saw: true, osc1Pulse: false, osc2Saw: true, osc2Pulse: false,
        osc2Detune: 0.24, oscMix: 0.50, filterSlope: '12dB', cutoff: 0.46, resonance: 0.16,
        fltEnvAmt: 0.58, fltAttack: 0.06, fltDecay: 0.48, fltSustain: 0.42, fltRelease: 0.32,
        ampAttack: 0.04, ampDecay: 0.45, ampSustain: 0.72, ampRelease: 0.36,
        masterVol: 0.68,
      },
    },
  ],
  strina: [
    {
      name: 'Velvet Solina Strings', category: 'Strings & Choir',
      params: {
        paraphonic: false, ensembleMode: 2, stereoWidth: 0.78,
        violinLevel: 0.84, violaLevel: 0.78, trumpetLevel: 0.0, hornLevel: 0.0,
        choirLevel: 0.28, contraLevel: 0.35, celloLevel: 0.45,
        crescendo: 0.28, sustain: 0.62, brilliance: 0.66, masterVol: 0.72,
      },
    },
  ],
};

// Full 4-slot A-D sequencer presets (v43.9)
const g16 = (s: string): boolean[] => Array.from({ length: 16 }, (_, i) => s[i] === 'x');

V437_PRESETS.shlol.push({
  name: 'Cyber Bassline 4-Bar',
  category: 'Arp & Seq',
  params: {
    revision: 'nova_mod', bpm: 130, gateLength: 0.55, glide: 0.14,
    vcoWave: 'saw', subLevel: 0.52, cutoff: 0.38, resonance: 0.62,
    fltEnvAmt: 0.58, envDecay: 0.26, envSustain: 0.08, envRelease: 0.14, masterVol: 0.68,
  },
  patternChainEnabled: true,
  patternRepeatCounts: [1, 1, 1, 1],
  patternSlots: [
    { label: 'A', populated: true, shlolNotes: [36, 36, 48, 36, 39, 36, 43, 36, 36, 48, 36, 41, 43, 39, 36, 39] },
    { label: 'B', populated: true, shlolNotes: [36, 48, 36, 48, 39, 51, 39, 43, 36, 48, 41, 53, 43, 55, 41, 39] },
    { label: 'C', populated: true, shlolNotes: [41, 41, 53, 41, 44, 41, 48, 41, 43, 43, 55, 43, 46, 43, 50, 43] },
    { label: 'D', populated: true, shlolNotes: [36, 39, 41, 43, 46, 48, 46, 43, 36, 48, 51, 55, 51, 48, 43, 39] },
  ],
});

V437_PRESETS.d808 = [
  {
    name: 'Miami Electro 4-Bar',
    category: 'Drum Kits',
    params: { revision: 'boom_mod', bpm: 126, shuffle: 0.04 },
    patternChainEnabled: true,
    patternRepeatCounts: [1, 1, 1, 1],
    patternSlots: [
      { label: 'A', populated: true, drumPattern: { bd: g16('x..x..x...x.....'), sd: g16('....x.......x...'), ch: g16('x.x.x.x.x.x.x.x.') }, drumAccents: g16('x...x...x...x...') },
      { label: 'B', populated: true, drumPattern: { bd: g16('x..x..x...x..x..'), sd: g16('....x.......x...'), ch: g16('x.x.x.x.x.x.x.x.'), cb: g16('..x...x...x...x.') }, drumAccents: g16('x...x...x...x...') },
      { label: 'C', populated: true, drumPattern: { bd: g16('x..x..x...x.....'), sd: g16('....x.......x...'), cp: g16('....x.......x...'), oh: g16('..x...x...x...x.') }, drumAccents: g16('x.x.x.x.x.x.x.x.') },
      { label: 'D', populated: true, drumPattern: { bd: g16('x..x..x...x...x.'), sd: g16('....x.....x.x...'), ch: g16('xxxxxxxxxxxxxxxx'), lt: g16('..........xx....'), ht: g16('..............xx') }, drumAccents: g16('x...x...x...x...') },
    ],
  },
];

V437_PRESETS.d909 = [
  {
    name: 'Warehouse Acid 4-Bar',
    category: 'Drum Kits',
    params: { revision: 'techno_clip', bpm: 136, shuffle: 0.0 },
    patternChainEnabled: true,
    patternRepeatCounts: [1, 1, 1, 1],
    patternSlots: [
      { label: 'A', populated: true, drumPattern: { bd: g16('x...x...x...x...'), ch: g16('..x...x...x...x.') }, drumAccents: g16('x...x...x...x...') },
      { label: 'B', populated: true, drumPattern: { bd: g16('x...x...x...x...'), ch: g16('x.x.x.x.x.x.x.x.'), cp: g16('....x.......x...') }, drumAccents: g16('x...x...x...x...') },
      { label: 'C', populated: true, drumPattern: { bd: g16('x...x...x...x...'), ch: g16('xxxxxxxxxxxxxxxx'), oh: g16('..x...x...x...x.'), sd: g16('....x.......x...') }, drumAccents: g16('x...x...x...x...') },
      { label: 'D', populated: true, drumPattern: { bd: g16('x...x...x...x.x.'), ch: g16('xxxxxxxxxxxxxxxx'), sd: g16('....x.....x.x.x.'), cr: g16('x...............') }, drumAccents: g16('x...x..x...x...x') },
    ],
  },
];

V437_PRESETS.vdsv = [
  {
    name: 'Synthpop Hex 4-Bar',
    category: 'Drum Kits',
    params: { revision: 'vdsv_1981', bpm: 122, shuffle: 0.02 },
    patternChainEnabled: true,
    patternRepeatCounts: [1, 1, 1, 1],
    patternSlots: [
      { label: 'A', populated: true, drumPattern: { bd: g16('x...x...x...x...'), hh: g16('x.x.x.x.x.x.x.x.') }, drumAccents: g16('x...x...x...x...') },
      { label: 'B', populated: true, drumPattern: { bd: g16('x...x...x...x...'), hh: g16('x.x.x.x.x.x.x.x.'), sd: g16('....x.......x...') }, drumAccents: g16('x...x...x...x...') },
      { label: 'C', populated: true, drumPattern: { bd: g16('x...x...x...x...'), hh: g16('x.x.x.x.x.x.x.x.'), sd: g16('....x.......x...'), lt: g16('......x.......x.') }, drumAccents: g16('x.x.x.x.x.x.x.x.') },
      { label: 'D', populated: true, drumPattern: { bd: g16('x...x...x...x...'), hh: g16('xxxxxxxxxxxxxxxx'), sd: g16('....x.....x.x...'), mt: g16('..........xx....'), ht: g16('............xx..'), cy: g16('x...............') }, drumAccents: g16('x...x...x...x...') },
    ],
  },
];