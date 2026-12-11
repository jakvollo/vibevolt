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
    xdPatch('Chrome Impact FM Hit', 'SFX & Perc', 32, 5, 0.62, [
      hold(90, 98), mod(2, 62, 8), mod(3, 54, 6), mod(4, 48, 5), mod(5, 42, 4), hold(76, 99),
    ]),
    xdPatch('Glass Anvil FM Hit', 'SFX & Perc', 32, 3, 0.60, [
      hold(86, 99), mod(1.414, 70, 12), mod(2.4, 62, 8), mod(3.7, 52, 6), mod(5.2, 42, 4), hold(80, 99),
    ]),
    xdPatch('Afterburner Bright Lead', 'Lead', 5, 4, 0.66, [
      hold(92), mod(2, 42, 64), hold(90), mod(3, 38, 58), hold(88), mod(7, 28, 48),
    ]),
    xdPatch('Velvet Prism Lead', 'Lead', 22, 3, 0.64, [
      hold(90), mod(1, 34, 70), hold(86), mod(2, 26, 62), mod(3, 20, 56), mod(5, 16, 48),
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
};