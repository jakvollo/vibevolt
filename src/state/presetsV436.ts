import type { SynthPreset, PresetCategory } from './presets.ts';

// Extra v43.6 factory presets: aggressive leads + multi-slot (A-D) sequencer/drum patterns.

function grid(s: string): boolean[] {
  return s.split('').map((c) => c === 'x' || c === 'X' || c === '1');
}

interface XdOpSpec {
  on?: boolean;
  ratio: number;
  level: number;
  detune?: number;
  velSens?: number;
  r: [number, number, number, number];
  l: [number, number, number, number];
}

function xdLead(
  name: string,
  category: PresetCategory,
  revision: 'mk1_12bit' | 'mk2_16bit',
  algorithm: number,
  feedback: number,
  lfo: { speed: number; pmd: number; amd: number },
  ops: [XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec],
  extra?: { masterVol?: number; channelFx?: Record<string, number | string | boolean> },
): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision, algorithm, feedback,
    lfoSpeed: lfo.speed, lfoPmd: lfo.pmd, lfoAmd: lfo.amd,
    masterVol: extra?.masterVol ?? 0.68,
  };
  ops.forEach((op, idx) => {
    const k = `op${idx + 1}`;
    params[`${k}.on`] = op.on ?? true;
    params[`${k}.ratio`] = op.ratio;
    params[`${k}.level`] = op.level;
    params[`${k}.detune`] = op.detune ?? 0;
    params[`${k}.velSens`] = op.velSens ?? 0;
    params[`${k}.r1`] = op.r[0];
    params[`${k}.r2`] = op.r[1];
    params[`${k}.r3`] = op.r[2];
    params[`${k}.r4`] = op.r[3];
    params[`${k}.l1`] = op.l[0];
    params[`${k}.l2`] = op.l[1];
    params[`${k}.l3`] = op.l[2];
    params[`${k}.l4`] = op.l[3];
  });
  return { name, category, params, ...(extra?.channelFx ? { channelFx: extra.channelFx } : {}) };
}

export const V436_EXTRA_PRESETS: Record<string, SynthPreset[]> = {
  xd7: [
    xdLead('Plasma Cutter Lead', 'Lead', 'mk2_16bit', 5, 7, { speed: 30, pmd: 2, amd: 0 }, [
      { ratio: 1, level: 97, velSens: 0, r: [99, 60, 40, 70], l: [99, 74, 62, 0] },
      { ratio: 2, level: 82, velSens: 5, r: [99, 72, 50, 74], l: [99, 40, 0, 0] },
      { ratio: 1, detune: 8, level: 92, velSens: 0, r: [99, 62, 42, 72], l: [99, 70, 58, 0] },
      { ratio: 5, level: 76, velSens: 6, r: [99, 78, 56, 76], l: [99, 28, 0, 0] },
      { ratio: 1, detune: -8, level: 88, velSens: 0, r: [99, 66, 46, 72], l: [99, 62, 50, 0] },
      { ratio: 9, level: 70, velSens: 6, r: [99, 84, 62, 78], l: [99, 14, 0, 0] },
    ]),
    xdLead('Vortex Sync Screamer', 'Lead', 'mk1_12bit', 16, 7, { speed: 26, pmd: 3, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 58, 38, 66], l: [99, 66, 48, 0] },
      { ratio: 1, detune: 6, level: 90, velSens: 4, r: [99, 64, 44, 68], l: [99, 58, 0, 0] },
      { ratio: 4, level: 84, velSens: 6, r: [99, 74, 52, 72], l: [99, 30, 0, 0] },
      { ratio: 1, detune: -6, level: 88, velSens: 0, r: [99, 60, 40, 68], l: [99, 54, 40, 0] },
      { ratio: 7, level: 74, velSens: 6, r: [99, 82, 60, 76], l: [99, 10, 0, 0] },
      { ratio: 2, level: 80, velSens: 5, r: [99, 70, 50, 72], l: [99, 34, 0, 0] },
    ], { masterVol: 0.7 }),
    xdLead('Neon Runner Lead', 'Lead', 'mk2_16bit', 22, 6, { speed: 34, pmd: 4, amd: 2 }, [
      { ratio: 1, level: 96, velSens: 0, r: [99, 56, 36, 64], l: [99, 72, 56, 0] },
      { ratio: 1, level: 84, velSens: 5, r: [99, 68, 48, 70], l: [99, 44, 0, 0] },
      { ratio: 1, detune: 5, level: 90, velSens: 0, r: [99, 58, 38, 66], l: [99, 68, 52, 0] },
      { ratio: 3, level: 78, velSens: 6, r: [99, 76, 54, 74], l: [99, 26, 0, 0] },
      { ratio: 6, level: 70, velSens: 6, r: [99, 80, 58, 76], l: [99, 12, 0, 0] },
      { ratio: 1, detune: -5, level: 86, velSens: 0, r: [99, 62, 42, 68], l: [99, 60, 44, 0] },
    ], { masterVol: 0.7 }),
    xdLead('Glass Fang Lead', 'Lead', 'mk2_16bit', 5, 4, { speed: 28, pmd: 3, amd: 0 }, [
      { ratio: 1, level: 94, velSens: 0, r: [99, 48, 30, 58], l: [99, 80, 64, 0] },
      { ratio: 3, level: 80, velSens: 5, r: [99, 66, 46, 68], l: [99, 34, 0, 0] },
      { ratio: 1, detune: 4, level: 88, velSens: 0, r: [99, 52, 34, 60], l: [99, 74, 58, 0] },
      { ratio: 7, level: 72, velSens: 6, r: [99, 78, 56, 72], l: [99, 18, 0, 0] },
      { ratio: 2, level: 76, velSens: 4, r: [99, 62, 44, 66], l: [99, 40, 0, 0] },
      { ratio: 11, level: 64, velSens: 6, r: [99, 86, 64, 78], l: [99, 8, 0, 0] },
    ], { masterVol: 0.72 }),
  ],
  xpanda: [
    {
      name: 'CEM Razor Unison Lead',
      category: 'Lead',
      params: {
        revision: 'vatrix12_mod', polyMode: 'unison', panSpread: 0.7, unisonDetune: 0.5,
        vco1Pitch: 0, vco1Saw: true, vco1Level: 0.92, vco2Pitch: 0, vco2Fine: 0.12, vco2Saw: true, vco2Level: 0.86,
        fmAmt: 0.16, fmDest: 'vco1',
        filterMode: 'lp4', cutoff: 0.5, resonance: 0.34, fltEnvAmt: 0.5, kbdTrack: 0.7,
        env1Attack: 0.001, env1Decay: 0.5, env1Sustain: 0.4, env1Release: 0.34,
        env2Attack: 0.001, env2Decay: 0.4, env2Sustain: 0.7, env2Release: 0.3,
        glide: 0.12, masterVol: 0.7,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.2, max: 0.92, depth: 0.32 },
        { source: 'velocity', target: 'xpanda.fmAmt', min: 0.05, max: 0.5, depth: 0.3 },
      ],
    },
    {
      name: 'Screaming Formant Lead',
      category: 'Lead',
      params: {
        revision: 'xpanda_1984', polyMode: 'mono', panSpread: 0.4,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.34, vco1Level: 0.9,
        vco2Pitch: 0, vco2Fine: 0.0, vco2Saw: true, vco2Level: 0.6,
        fmAmt: 0.28, fmDest: 'vcf',
        filterMode: 'ap3', cutoff: 0.58, resonance: 0.42, fltEnvAmt: 0.6, kbdTrack: 0.6,
        env1Attack: 0.001, env1Decay: 0.42, env1Sustain: 0.3, env1Release: 0.3,
        env2Attack: 0.001, env2Decay: 0.36, env2Sustain: 0.72, env2Release: 0.28,
        glide: 0.06, masterVol: 0.68,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.25, max: 0.95, depth: 0.34 },
      ],
    },
  ],
  shlol: [
    {
      name: 'Acid 4-Bar Sequence',
      category: 'Arp & Seq',
      params: {
        revision: 'nova_mod', bpm: 128, gateLength: 0.5, glide: 0.1,
        vcoWave: 'saw', subLevel: 0.45,
        cutoff: 0.34, resonance: 0.72, fltEnvAmt: 0.66, kbdTrack: 0.4,
        envSustain: 0.05, envDecay: 0.28, envRelease: 0.16, masterVol: 0.7,
      },
      patternChainEnabled: true,
      patternRepeatCounts: [1, 1, 1, 1],
      patternSlots: [
        { label: 'A', populated: true, shlolNotes: [36, 36, 48, 36, 39, 36, 43, 36, 36, 48, 36, 39, 41, 43, 41, 39] },
        { label: 'B', populated: true, shlolNotes: [36, 36, 48, 36, 39, 36, 43, 36, 36, 48, 36, 39, 43, 44, 43, 39] },
        { label: 'C', populated: true, shlolNotes: [48, 48, 60, 48, 51, 48, 55, 48, 48, 60, 48, 51, 53, 55, 53, 51] },
        { label: 'D', populated: true, shlolNotes: [36, 38, 39, 41, 43, 41, 39, 38, 36, 43, 48, 51, 54, 51, 48, 43] },
      ],
    },
  ],
  d808: [
    {
      name: 'Trap 4-Bar Groove',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 140, shuffle: 0.06 },
      patternChainEnabled: true,
      patternRepeatCounts: [2, 2, 1, 1],
      patternSlots: [
        { label: 'A', populated: true, drumPattern: { bd: grid('x..x..x...x.....') }, drumAccents: grid('x....x..x....x..') },
        { label: 'B', populated: true, drumPattern: { bd: grid('x..x..x...x.....'), ch: grid('x.x.x.x.x.x.x.x.') }, drumAccents: grid('x....x..x....x..') },
        { label: 'C', populated: true, drumPattern: { bd: grid('x..x..x...x.....'), ch: grid('x.x.x.x.x.x.x.x.'), sd: grid('....x.......x...') }, drumAccents: grid('x.x.x.x.x.x.x.x.') },
        { label: 'D', populated: true, drumPattern: { bd: grid('x..x..x...x...x.'), ch: grid('xxxxxxxxxxxxxxxx'), sd: grid('..x.x.x...x.x.x.'), cb: grid('....x.......x...') }, drumAccents: grid('x...x...x...x...') },
      ],
    },
  ],
  d909: [
    {
      name: 'Techno 4-Bar Drive',
      category: 'Drum Kits',
      params: { revision: 'techno_clip', bpm: 132, shuffle: 0.0 },
      patternChainEnabled: true,
      patternRepeatCounts: [1, 1, 1, 1],
      patternSlots: [
        { label: 'A', populated: true, drumPattern: { bd: grid('x...x...x...x...'), ch: grid('x.x.x.x.x.x.x.x.') }, drumAccents: grid('x...x...x...x...') },
        { label: 'B', populated: true, drumPattern: { bd: grid('x...x...x...x...'), ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x...x...x...x.') }, drumAccents: grid('x...x...x...x...') },
        { label: 'C', populated: true, drumPattern: { bd: grid('x...x...x...x...'), ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x...x...x...x.'), cp: grid('....x.......x...') }, drumAccents: grid('x...x...x...x...') },
        { label: 'D', populated: true, drumPattern: { bd: grid('x...x...x...x...'), ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x...x...x...x.'), cp: grid('....x...x...x...'), cr: grid('x...............') }, drumAccents: grid('x...x..x...x...x') },
      ],
    },
  ],
  leandrum: [
    {
      name: 'Pop 4-Bar Kit',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 118, shuffle: 0.08 },
      patternChainEnabled: true,
      patternRepeatCounts: [2, 2, 1, 1],
      patternSlots: [
        { label: 'A', populated: true, drumPattern: { bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('x.x.x.x.x.x.x.x.') }, drumAccents: grid('x...x...x...x...') },
        { label: 'B', populated: true, drumPattern: { bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x...x...x...x.') }, drumAccents: grid('x...x...x...x...') },
        { label: 'C', populated: true, drumPattern: { bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x...x...x...x.'), cb: grid('x...x...x...x...') }, drumAccents: grid('x.x.x.x.x.x.x.x.') },
        { label: 'D', populated: true, drumPattern: { bd: grid('x...x...x...x...'), sd: grid('....x.....x.x...'), lt: grid('..........xx....'), mt: grid('............xx..'), ht: grid('..............xx'), cr: grid('x.......x.......') }, drumAccents: grid('x...x...x...x...') },
      ],
    },
  ],
  vdsv: [
    {
      name: 'Electro 4-Bar Kit',
      category: 'Drum Kits',
      params: { revision: 'vdsv_1981', bpm: 126, shuffle: 0.0 },
      patternChainEnabled: true,
      patternRepeatCounts: [1, 1, 1, 1],
      patternSlots: [
        { label: 'A', populated: true, drumPattern: { bd: grid('x...x...x...x...'), hh: grid('x.x.x.x.x.x.x.x.') }, drumAccents: grid('x...x...x...x...') },
        { label: 'B', populated: true, drumPattern: { bd: grid('x...x...x...x...'), hh: grid('x.x.x.x.x.x.x.x.'), sd: grid('....x.......x...') }, drumAccents: grid('x...x...x...x...') },
        { label: 'C', populated: true, drumPattern: { bd: grid('x...x...x...x...'), hh: grid('x.x.x.x.x.x.x.x.'), sd: grid('....x.......x...'), lt: grid('....x.......x...'), mt: grid('......x.....x...') }, drumAccents: grid('x.x.x.x.x.x.x.x.') },
        { label: 'D', populated: true, drumPattern: { bd: grid('x...x...x...x...'), hh: grid('x.x.x.x.x.x.x.x.'), sd: grid('....x.....x.x...'), ht: grid('..........xx....'), cy: grid('x...............') }, drumAccents: grid('x...x...x...x...') },
      ],
    },
  ],
};
