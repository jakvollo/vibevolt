// Second factory expansion (FM, matrix poly, west coast, supersaw and semi-modular patches).
import type { SynthPreset } from './presets.ts';

export const EXPANSION1_PRESETS: Record<string, SynthPreset[]> = {};
const add = (inst: string, name: string, category: string, params: Record<string, any>, extra: any = {}) =>
  (EXPANSION1_PRESETS[inst] ??= []).push({ name, category: category as SynthPreset['category'], params, ...extra });
// Unipolar mod wheel route; values are normalised to the parameter range.
const wheel = (target: string, from: number, to: number) => ({ source: 'modWheel' as const, target, min: from, max: to, depth: 1 });

// ---- shared helpers ------------------------------------------------------
const macro = (inst: string, routes: Array<[string, number, number]>) => ({
  macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
  modRoutes: routes.map(([key, min, max]) => ({
    source: 'macro1' as const, target: `${inst}.${key}`, min, max, depth: 1, bipolar: true,
  })),
});
const hall = (mix: number, decay = 0.62) => ({ reverbEnabled: true, reverbModel: 'hall_224', reverbMix: mix, reverbDecay: decay });
const echo = (mix: number, fb = 0.38) => ({ delayEnabled: true, delayMix: mix, delayFeedback: fb });
const chorus = (mix: number) => ({ modEnabled: true, modMode: 'chorus', modMix: mix });

// ---- XD7: op = [ratio, level, r1, r2, l2, r3, l3, r4, velSens, detune] ----
function xd(name: string, category: string, algorithm: number, feedback: number, ops: number[][], extra: any = {}, lfo = [35, 0, 0]) {
  const params = { revision: 'mk2_16bit', algorithm, feedback, transpose: 0, lfoSpeed: lfo[0], lfoPmd: lfo[1], lfoAmd: lfo[2], lfoWave: 'sine', masterVol: 0.72 };
  for (let i = 0; i < 6; i++) {
    const [ratio, level, r1, r2, l2, r3, l3, r4, velSens = 0, detune = 0] = ops[i] ?? [1, 0, 99, 99, 0, 99, 0, 99];
    Object.assign(params, {
      [`op${i + 1}.on`]: level > 0, [`op${i + 1}.ratio`]: ratio, [`op${i + 1}.level`]: level,
      [`op${i + 1}.detune`]: detune, [`op${i + 1}.velSens`]: velSens,
      [`op${i + 1}.r1`]: r1, [`op${i + 1}.r2`]: r2, [`op${i + 1}.r3`]: r3, [`op${i + 1}.r4`]: r4,
      [`op${i + 1}.l1`]: 99, [`op${i + 1}.l2`]: l2, [`op${i + 1}.l3`]: l3, [`op${i + 1}.l4`]: 0,
    });
  }
  const p = params as Record<string, any>;
  // Mod wheel: vibrato on leads and pads, brighter modulator elsewhere.
  const route = category === 'Lead' || category === 'Pad'
    ? wheel('xd7.lfoPmd', p.lfoPmd / 99, Math.min(1, (p.lfoPmd + 28) / 99))
    : wheel('xd7.op2.level', p['op2.level'] / 99, Math.min(1, (p['op2.level'] + 24) / 99));
  add('xd7', name, category, params, { ...extra, modRoutes: [route] });
}

// Algorithm 5: three pairs (2>1, 4>3, 6>5). Algorithm 1: 2>1 and 6>5>4>3.
xd('Glass Tine Keys', 'Keys & Bells', 5, 4, [
  [1, 99, 96, 30, 70, 22, 0, 60], [14, 52, 95, 55, 30, 30, 0, 70, 6],
  [1, 92, 95, 28, 78, 20, 0, 55, 1, 3], [1, 72, 94, 40, 60, 25, 0, 55, 4],
  [1, 90, 96, 26, 80, 18, 0, 55, 1, -3], [1, 68, 95, 45, 55, 25, 0, 55, 4],
], { channelFx: { ...chorus(0.3), ...hall(0.18) } });
xd('Rubber Knuckle Bass', 'Bass', 1, 6, [
  [0.5, 99, 99, 45, 82, 30, 70, 72, 1], [0.5, 80, 99, 62, 45, 35, 20, 70, 5],
  [1, 90, 99, 48, 70, 30, 55, 72], [1, 74, 99, 66, 35, 40, 0, 70, 4],
  [2, 60, 99, 70, 30, 45, 0, 70, 3], [1, 55, 99, 75, 20, 50, 0, 70, 3],
]);
xd('Brass Section Swell', 'Brass & Poly', 22, 6, [
  [1, 96, 62, 40, 88, 30, 84, 58, 2], [1, 76, 55, 35, 80, 28, 70, 55, 3],
  [1, 90, 60, 40, 90, 30, 86, 58, 2, 4], [1, 86, 58, 38, 90, 30, 86, 58, 2, -4],
  [2, 72, 64, 40, 85, 30, 75, 58, 2, 2], [1, 70, 50, 30, 85, 28, 78, 55, 3],
], { channelFx: { ...hall(0.16) } });
xd('Cathedral Drawbars', 'Keys & Bells', 32, 0, [
  [0.5, 90, 85, 50, 99, 50, 99, 60], [1, 92, 85, 50, 99, 50, 99, 60],
  [2, 80, 82, 50, 99, 50, 99, 60], [3, 66, 82, 50, 99, 50, 99, 60],
  [4, 62, 80, 50, 99, 50, 99, 60], [6, 50, 80, 50, 99, 50, 99, 60],
], { channelFx: { ...chorus(0.35), ...hall(0.34, 0.78) } });
xd('Frost Mallet', 'Keys & Bells', 5, 2, [
  [1, 99, 99, 42, 45, 26, 0, 48, 2], [3.5, 70, 99, 58, 25, 32, 0, 50, 4],
  [2, 80, 99, 50, 30, 30, 0, 48, 2], [7, 56, 99, 68, 15, 40, 0, 50, 4],
  [4, 62, 99, 60, 20, 34, 0, 46, 2, 5], [9, 44, 99, 76, 8, 45, 0, 50, 4],
], { channelFx: { ...echo(0.18, 0.3), ...hall(0.26) } });
xd('Slow Aurora Pad', 'Pad', 5, 3, [
  [1, 94, 36, 28, 92, 20, 90, 34, 0, 5], [1, 62, 28, 22, 80, 18, 72, 34],
  [1, 92, 34, 28, 92, 20, 90, 34, 0, -5], [2, 56, 24, 20, 82, 16, 68, 34],
  [2, 70, 32, 26, 90, 20, 86, 34, 0, 2], [3, 48, 22, 18, 75, 16, 60, 34],
], { channelFx: { ...chorus(0.4), ...hall(0.42, 0.86) } }, [22, 6, 0]);
xd('Metal Sheet Hit', 'SFX & Perc', 1, 7, [
  [1, 99, 99, 38, 55, 24, 0, 40, 2], [3.5, 86, 99, 45, 45, 28, 0, 40, 3],
  [1.5, 90, 99, 40, 50, 26, 0, 40, 2], [5.3, 82, 99, 48, 40, 30, 0, 40],
  [7.1, 76, 99, 52, 35, 32, 0, 40], [11.3, 70, 99, 60, 20, 36, 0, 40],
], { channelFx: { ...hall(0.3, 0.7) } });
xd('Reed Pipe Lead', 'Lead', 16, 6, [
  [1, 99, 72, 40, 92, 30, 90, 66, 2], [1, 72, 70, 45, 80, 30, 72, 66, 3],
  [2, 58, 68, 45, 75, 30, 65, 66, 3], [1, 50, 66, 45, 70, 30, 55, 66],
  [3, 46, 70, 45, 70, 30, 60, 66, 3], [1, 40, 64, 40, 70, 30, 55, 66],
], { channelFx: { ...echo(0.2, 0.34) } }, [38, 10, 0]);
xd('Plucked Wire', 'Arp & Seq', 8, 5, [
  [1, 99, 99, 48, 40, 30, 0, 62, 3], [3, 68, 99, 64, 20, 40, 0, 62, 5],
  [1, 90, 99, 50, 35, 30, 0, 62, 3, 4], [5, 56, 99, 68, 15, 42, 0, 62, 5],
  [1, 52, 99, 70, 10, 45, 0, 62, 4], [2, 48, 99, 72, 8, 45, 0, 62, 4],
], { channelFx: { ...echo(0.26, 0.45) } });
xd('Sub Sine Floor', 'Bass', 32, 0, [
  [0.5, 99, 99, 40, 92, 30, 90, 72], [1, 58, 99, 55, 60, 35, 40, 72, 3],
], {});
xd('Harmonic Choir Air', 'Pad', 18, 5, [
  [1, 99, 40, 30, 92, 22, 88, 38], [1, 58, 34, 28, 80, 20, 68, 38],
  [2, 46, 30, 24, 76, 18, 62, 38, 0, 3], [3, 44, 28, 22, 72, 18, 55, 38],
  [1, 40, 26, 20, 70, 16, 52, 38, 0, -3], [5, 30, 24, 20, 65, 16, 45, 38],
], { channelFx: { ...chorus(0.35), ...hall(0.4, 0.8) } }, [30, 9, 6]);
xd('Data Rain', 'SFX & Perc', 22, 7, [
  [4, 92, 99, 70, 10, 50, 0, 60, 2], [9.5, 84, 99, 75, 5, 55, 0, 60],
  [6, 80, 99, 66, 10, 48, 0, 60], [8, 72, 99, 70, 8, 50, 0, 60],
  [12, 64, 99, 76, 4, 55, 0, 60], [13.7, 78, 80, 40, 60, 30, 30, 60],
], { channelFx: { ...echo(0.34, 0.55), ...hall(0.24) } }, [66, 40, 0]);

// ---- X-Panda -------------------------------------------------------------
const XP = {
  revision: 'xpanda_1984', vco1Pitch: 0, vco1Tri: false, vco1Saw: true, vco1Pulse: false, vco1Pw: 0.5, vco1Level: 0.8,
  vco2Pitch: 0, vco2Fine: 0.08, vco2Tri: false, vco2Saw: true, vco2Pulse: false, vco2Pw: 0.5, vco2Sync: false, vco2Level: 0.7,
  fmAmt: 0, fmDest: 'vco1', noiseLevel: 0, filterMode: 'lp4', cutoff: 0.55, resonance: 0.25, fltEnvAmt: 0.3, kbdTrack: 0.5,
  env1Attack: 0.02, env1Decay: 0.4, env1Sustain: 0.5, env1Release: 0.35,
  env2Attack: 0.01, env2Decay: 0.4, env2Sustain: 0.85, env2Release: 0.35,
  env3Delay: 0, env3Attack: 0.2, env3Decay: 0.5, env3Sustain: 0.3, env3Release: 0.4,
  lfo1Rate: 0.35, lfo1Shape: 'tri', lfo2Rate: 0.2, lfo2Shape: 'sine', lfo3Rate: 0.55, lfo3Shape: 'sh',
  rampTime: 0.4, lagRate: 0, polyMode: 'poly', unisonDetune: 0.3, panSpread: 0.45, masterVol: 0.76,
};
function xp(name: string, category: string, over: Record<string, any>, mods: any[][] = [], extra: any = {}) {
  const params: Record<string, any> = { ...XP, ...over };
  for (let i = 1; i <= 10; i++) {
    const [src = 'none', dst = 'cutoff', amt = 0] = mods[i - 1] ?? [];
    Object.assign(params, { [`mod${i}Src`]: src, [`mod${i}Dst`]: dst, [`mod${i}Amt`]: amt });
  }
  const m = macro('xpanda', [['cutoff', Math.max(0, params.cutoff - 0.35), Math.min(1, params.cutoff + 0.4)], ['resonance', Math.max(0, params.resonance - 0.2), Math.min(1, params.resonance + 0.3)]]);
  m.modRoutes.push(wheel('xpanda.cutoff', params.cutoff, Math.min(1, params.cutoff + 0.32)) as any);
  add('xpanda', name, category, params, { ...m, ...extra });
}
xp('Harbour Fog Pad', 'Pad', { vco2Fine: 0.14, cutoff: 0.42, env1Attack: 0.6, env2Attack: 0.55, env2Release: 0.75, lfo1Rate: 0.12, panSpread: 0.7 },
  [['lfo1', 'cutoff', 0.18], ['lfo2', 'vco2Pw', 0.3]], { channelFx: { ...chorus(0.4), ...hall(0.36, 0.82) } });
xp('Notch Tide', 'Pad', { filterMode: 'notch2', cutoff: 0.5, resonance: 0.55, env2Attack: 0.45, env2Release: 0.7 },
  [['lfo2', 'cutoff', 0.42], ['lfo1', 'pan', 0.4]], { channelFx: { ...hall(0.3, 0.75) } });
xp('Phase Choir', 'Pad', { filterMode: 'ph3_lp1', cutoff: 0.48, resonance: 0.6, vco1Pulse: true, vco1Saw: false, env2Attack: 0.5, env2Release: 0.65 },
  [['lfo1', 'cutoff', 0.3], ['lfo2', 'vco1Pw', 0.35]], { channelFx: { ...hall(0.34) } });
xp('Iron Sync Lead', 'Lead', { vco2Sync: true, vco2Pitch: 7, cutoff: 0.66, resonance: 0.3, env1Decay: 0.55, lagRate: 0.12, polyMode: 'unison', unisonDetune: 0.18 },
  [['env1', 'vco2Pitch', 0.45], ['wheel', 'vco2Pitch', 0.7]], { channelFx: { ...echo(0.22, 0.4) } });
xp('Glass FM Lead', 'Lead', { vco1Tri: true, vco1Saw: false, vco2Pitch: 19, vco2Tri: true, vco2Saw: false, fmAmt: 0.28, cutoff: 0.72, env2Decay: 0.5 },
  [['env3', 'fmAmt', 0.35], ['ramp', 'vco12Pitch', 0.02], ['vel', 'fmAmt', 0.2]], { channelFx: { ...echo(0.24), ...hall(0.16) } });
xp('Band Walker Bass', 'Bass', { vco1Pitch: -12, vco2Pitch: -12, vco2Pulse: true, vco2Saw: false, filterMode: 'bp2', cutoff: 0.36, resonance: 0.4, fltEnvAmt: 0.55, env1Decay: 0.25, env1Sustain: 0.15, env2Decay: 0.3, env2Sustain: 0.6, env2Release: 0.12, panSpread: 0.1, masterVol: 0.95 },
  [['vel', 'fltEnvAmt', 0.3]]);
xp('Deep Keel Bass', 'Bass', { vco1Pitch: -12, vco2Pitch: -24, vco2Tri: true, vco2Saw: false, filterMode: 'lp4', cutoff: 0.26, resonance: 0.18, fltEnvAmt: 0.4, env1Decay: 0.3, env1Sustain: 0.2, env2Release: 0.1, panSpread: 0, masterVol: 0.9 },
  [['vel', 'cutoff', 0.2]]);
xp('Copper Brass', 'Brass & Poly', { filterMode: 'lp3', cutoff: 0.4, fltEnvAmt: 0.5, env1Attack: 0.12, env1Decay: 0.45, env1Sustain: 0.6, env2Attack: 0.06 },
  [['vel', 'fltEnvAmt', 0.35], ['lfo1', 'vco2Pitch', 0.015]], { channelFx: { ...chorus(0.25), ...hall(0.14) } });
xp('Hollow Pulse Keys', 'Keys & Bells', { vco1Pulse: true, vco1Saw: false, vco1Pw: 0.22, vco2Pulse: true, vco2Saw: false, vco2Pitch: 12, vco2Level: 0.4, filterMode: 'hp2_lp1', cutoff: 0.58, env2Decay: 0.5, env2Sustain: 0.3, env1Sustain: 0.2 },
  [['vel', 'cutoff', 0.25]], { channelFx: { ...chorus(0.3), ...echo(0.16) } });
xp('Ring Tower Bell', 'Keys & Bells', { vco1Tri: true, vco1Saw: false, vco2Tri: true, vco2Saw: false, vco2Pitch: 17, fmAmt: 0.45, filterMode: 'lp2', cutoff: 0.7, env2Attack: 0, env2Decay: 0.75, env2Sustain: 0, env2Release: 0.7, env3Attack: 0, env3Decay: 0.55, env3Sustain: 0 },
  [['env3', 'fmAmt', 0.3]], { channelFx: { ...hall(0.38, 0.8) } });
xp('Clockwork Sample Arp', 'Arp & Seq', { cutoff: 0.4, resonance: 0.58, env2Decay: 0.22, env2Sustain: 0.1, env2Release: 0.18, lfo3Rate: 0.7 },
  [['lfo3', 'cutoff', 0.45], ['lfo3', 'pan', 0.6]], { channelFx: { ...echo(0.32, 0.5) } });
xp('Highwire Pluck', 'Arp & Seq', { filterMode: 'hp2', cutoff: 0.34, resonance: 0.3, env2Decay: 0.2, env2Sustain: 0, env2Release: 0.2, vco2Pitch: 12 },
  [['env1', 'resonance', 0.2]], { channelFx: { ...echo(0.3, 0.46), ...hall(0.18) } });
xp('Engine Room Drone', 'SFX & Perc', { vco1Pitch: -24, vco2Pitch: -17, fmAmt: 0.6, fmDest: 'vcf', noiseLevel: 0.18, cutoff: 0.32, resonance: 0.7, env2Attack: 0.6, env2Release: 0.8, lfo2Rate: 0.06 },
  [['lfo2', 'cutoff', 0.35], ['lfo3', 'resonance', 0.2], ['lfo1', 'pan', 0.5]], { channelFx: { ...hall(0.4, 0.88) } });
xp('Static Weather', 'SFX & Perc', { vco1Level: 0, vco2Level: 0, noiseLevel: 0.85, filterMode: 'bp2', cutoff: 0.45, resonance: 0.78, env2Attack: 0.5, env2Release: 0.75 },
  [['lfo3', 'cutoff', 0.4], ['lfo2', 'pan', 0.7]], { channelFx: { ...echo(0.3, 0.55), ...hall(0.34) } });
xp('Triple Ramp Riser', 'SFX & Perc', { cutoff: 0.2, resonance: 0.5, rampTime: 0.95, env2Release: 0.6, polyMode: 'unison', unisonDetune: 0.45 },
  [['ramp', 'cutoff', 0.75], ['ramp', 'vco12Pitch', 0.3], ['ramp', 'noiseLvl', 0.4]], { channelFx: { ...hall(0.3) } });

// ---- West 259 -------------------------------------------------------------
const WC = {
  revision: 'wc259_1975', waveMorph: 0.3, foldTimbre: 0.35, foldSymmetry: 0.5, subLevel: 0, modMode: 'track', modWave: 'sine',
  modCoarse: 12, modFine: 0, fmIndex: 0.1, amAmt: 0, modToFold: 0, lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.05,
  lpgRes: 0.2, lpgDecay: 0.45, strikeAmt: 0.6, f1Attack: 0.01, f1Decay: 0.45, f1Curve: 0.5, f1Loop: false, f2Attack: 0.05,
  f2Decay: 0.5, f2Loop: false, f2ToFold: 0.2, f2ToFm: 0, f2ToPitch: 0, rndRate: 0.3, rndSmooth: 0.4, rndToFold: 0,
  rndToPitch: 0, polyMode: 'poly', glide: 0, masterVol: 0.71,
};
function wc(name: string, category: string, over: Record<string, any>, extra: any = {}) {
  const params: Record<string, any> = { ...WC, ...over };
  const m = macro('wc259', [['foldTimbre', Math.max(0, params.foldTimbre - 0.25), Math.min(1, params.foldTimbre + 0.5)], ['fmIndex', Math.max(0, params.fmIndex - 0.1), Math.min(1, params.fmIndex + 0.35)]]);
  m.modRoutes.push(wheel('wc259.foldTimbre', params.foldTimbre, Math.min(1, params.foldTimbre + 0.35)) as any);
  add('wc259', name, category, params, { ...m, ...extra });
}
// Bamboo: hollow resonant body, inharmonic knock with a tiny pitch drop, very short gate.
wc('Bamboo Strike', 'Keys & Bells', {
  waveMorph: 0.14, foldTimbre: 0.16, modCoarse: 19, modFine: 0.37, fmIndex: 0.07, lpgMode: 'both', lpgSpeed: 'fast',
  lpgDecay: 0.24, lpgOffset: 0, lpgRes: 0.62, strikeAmt: 1, f1Attack: 0, f1Decay: 0.2, f2Attack: 0, f2Decay: 0.05,
  f2ToFold: 0.12, f2ToFm: 0.55, f2ToPitch: 0.14, rndRate: 0.5, rndToFold: 0.08, masterVol: 0.9,
}, { channelFx: { ...hall(0.18, 0.4) } });
wc('Folded Sub Bass', 'Bass', { subLevel: 0.7, foldTimbre: 0.28, lpgDecay: 0.4, modCoarse: 0, polyMode: 'mono', glide: 0.08 });
wc('Looping Insects', 'SFX & Perc', { f1Loop: true, f1Attack: 0.02, f1Decay: 0.14, f2Loop: true, f2Decay: 0.62, f2ToFm: 0.4, rndRate: 0.7, rndToPitch: 0.25, fmIndex: 0.3 }, { channelFx: { ...echo(0.3, 0.5) } });
wc('Random Garden', 'Arp & Seq', { f1Loop: true, f1Attack: 0, f1Decay: 0.24, rndRate: 0.55, rndSmooth: 0.05, rndToFold: 0.5, rndToPitch: 0.35, lpgSpeed: 'fast' }, { channelFx: { ...echo(0.34, 0.48), ...hall(0.3) } });
wc('Molten Fold Lead', 'Lead', { revision: 'wc259_hot', foldTimbre: 0.62, foldSymmetry: 0.62, lpgMode: 'vca', f1Attack: 0.04, f1Decay: 0.8, polyMode: 'mono', glide: 0.14, modToFold: 0.25 }, { channelFx: { ...echo(0.22) } });
wc('Low Gate Cloud', 'Pad', { lpgSpeed: 'slow', lpgDecay: 0.85, f1Attack: 0.6, f1Decay: 0.85, f2Loop: true, f2Attack: 0.5, f2Decay: 0.75, f2ToFold: 0.4, lpgOffset: 0.2 }, { channelFx: { ...chorus(0.3), ...hall(0.44, 0.86) } });

// ---- HS8000 ---------------------------------------------------------------
const VP = {
  revision: 'vp8000_1997', oscBalance: 0.5, xmod: 0, pitchEnvDepth: 0, pitchEnvDecay: 0.3, osc1Wave: 'hypersaw', osc1Ctrl1: 0.5,
  osc1Ctrl2: 0.6, osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.1, osc2Pw: 0.5, osc2Sync: false, ringMod: false, lfo1Rate: 0.35,
  lfo1Shape: 'tri', lfo1PitchAmt: 0, lfo2Rate: 0.25, lfo2CtrlAmt: 0, filterType: 'lpf', slope24: true, cutoff: 0.62,
  resonance: 0.2, fltEnvAmt: 0.25, keyFollow: 0.4, fltLfoAmt: 0, fltAttack: 0.01, fltDecay: 0.45, fltSustain: 0.55,
  fltRelease: 0.35, ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.85, ampRelease: 0.35, unison: false, unisonMode: 'poly',
  unisonDetune: 0.25, portamento: 0, toneBass: 0.5, toneTreble: 0.5, chorusMix: 0.2, delayTime: 0.4, delayFeedback: 0.3,
  delayMix: 0, masterVol: 0.7, lfo1Sync: false, lfo2Sync: false, delaySync: true,
};
function vp(name: string, category: string, over: Record<string, any>) {
  const params: Record<string, any> = { ...VP, ...over };
  const m = macro('vp8000', [['cutoff', Math.max(0, params.cutoff - 0.35), Math.min(1, params.cutoff + 0.35)], ['osc1Ctrl1', 0.15, 0.95]]);
  m.modRoutes.push(wheel('vp8000.cutoff', params.cutoff, Math.min(1, params.cutoff + 0.3)) as any);
  add('vp8000', name, category, params, m);
}
vp('Skyline Stack', 'Lead', { unison: true, osc1Ctrl1: 0.68, cutoff: 0.74, delayMix: 0.22, delayFeedback: 0.4 });
vp('Velvet Super Pad', 'Pad', { osc1Ctrl1: 0.45, cutoff: 0.46, ampAttack: 0.5, ampRelease: 0.7, fltAttack: 0.55, chorusMix: 0.5 });
vp('Feedback Howl', 'Lead', { osc1Wave: 'feedback', osc1Ctrl1: 0.6, osc1Ctrl2: 0.55, lfo1PitchAmt: 0.02, portamento: 0.15, delayMix: 0.2 });
vp('Reese Harbour', 'Bass', { osc1Wave: 'saw', osc2Range: -12, osc2Fine: 0.28, cutoff: 0.34, resonance: 0.15, chorusMix: 0.1, toneBass: 0.62, ampRelease: 0.15 });
vp('Ring Signal Stab', 'Brass & Poly', { ringMod: true, osc2Range: 7, pitchEnvDepth: 0.2, pitchEnvDecay: 0.18, fltDecay: 0.28, fltSustain: 0.2, ampSustain: 0.4, ampDecay: 0.3, delayMix: 0.24 });
vp('Wind Tunnel', 'SFX & Perc', { osc1Wave: 'noise', filterType: 'bpf', cutoff: 0.4, resonance: 0.7, fltLfoAmt: 0.45, lfo1Rate: 0.12, ampAttack: 0.55, ampRelease: 0.75, delayMix: 0.3 });

// ---- V-Xa ----------------------------------------------------------------
const OV = {
  revision: 'ovxa_12', panSpread: 0.6, unison: false, lfoRate: 0.3, lfoShape: 'sine', lfoOscAmt: 0, lfoFltAmt: 0,
  lfoPwmAmt: 0, osc1Pitch: 0, osc1Saw: true, osc1Pulse: false, osc2Pitch: 0, osc2Detune: 0.08, osc2Saw: true,
  osc2Pulse: false, pw: 0.5, osc2Sync: false, xmod: 0, noiseLevel: 0, cutoff: 0.5, resonance: 0.22, fltEnvAmt: 0.4,
  svfMorph: 0, svfBandpass: false, kbdTrack: true, fltAttack: 0.02, fltDecay: 0.42, fltSustain: 0.4, fltRelease: 0.35,
  ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.8, ampRelease: 0.35, fEnvOsc2: 0, masterVol: 0.65,
};
function ov(name: string, category: string, over: Record<string, any>, wheelTo: [string, number, number]) {
  const params: Record<string, any> = { ...OV, ...over };
  add('ovxa', name, category, params, {
    modRoutes: [wheel(`ovxa.${wheelTo[0]}`, wheelTo[1], wheelTo[2])],
  });
}
ov('Velvet Expressive Keys', 'Keys & Bells', { osc2Saw: false, osc2Pulse: true, pw: 0.42, osc2Detune: 0.05, panSpread: 0.4, cutoff: 0.34, resonance: 0.1, fltEnvAmt: 0.34, fltAttack: 0.0, fltDecay: 0.56, fltSustain: 0.2, fltRelease: 0.42, ampAttack: 0.008, ampDecay: 0.7, ampSustain: 0.42, ampRelease: 0.46 }, ['cutoff', 0.34, 0.66]);
ov('Torn Sync Lead', 'Lead', { osc1Saw: false, osc2Sync: true, osc2Pitch: 7, fEnvOsc2: 0.62, cutoff: 0.7, resonance: 0.18, fltDecay: 0.6, fltSustain: 0.25, ampSustain: 0.9, ampRelease: 0.2 }, ['fEnvOsc2', 0.62, 1.0]);
ov('Cross-Mod Bell Tower', 'Keys & Bells', { osc1Saw: false, osc1Pulse: true, osc2Saw: false, osc2Pulse: true, osc2Pitch: 19, osc2Detune: 0.02, xmod: 0.46, cutoff: 0.66, resonance: 0.12, fltEnvAmt: 0.2, fltDecay: 0.62, ampDecay: 0.74, ampSustain: 0.0, ampRelease: 0.68 }, ['xmod', 0.46, 0.8]);
ov('Pulse Width Cloud', 'Pad', { osc1Saw: false, osc1Pulse: true, osc2Saw: false, osc2Pulse: true, osc2Detune: 0.1, pw: 0.5, lfoPwmAmt: 0.62, lfoRate: 0.2, lfoShape: 'tri', panSpread: 0.85, cutoff: 0.46, fltEnvAmt: 0.18, ampAttack: 0.55, ampRelease: 0.68, fltAttack: 0.6 }, ['cutoff', 0.46, 0.8]);
ov('Random Voltage Stabs', 'Arp & Seq', { lfoShape: 'sh', lfoRate: 0.66, lfoFltAmt: 0.62, cutoff: 0.4, resonance: 0.52, fltEnvAmt: 0.2, ampDecay: 0.3, ampSustain: 0.5, ampRelease: 0.18 }, ['lfoFltAmt', 0.62, 1.0]);
ov('Hollow Fifth Organ', 'Keys & Bells', { osc1Saw: false, osc1Pulse: true, osc2Saw: false, osc2Pulse: true, osc2Pitch: 7, osc2Detune: 0.01, pw: 0.5, cutoff: 0.6, resonance: 0.08, fltEnvAmt: 0.0, ampAttack: 0.004, ampSustain: 1.0, ampRelease: 0.08 }, ['lfoOscAmt', 0.0, 0.12]);
ov('Notch Glass Pluck', 'Arp & Seq', { osc2Pitch: 12, svfMorph: 0.5, cutoff: 0.42, resonance: 0.6, fltEnvAmt: 0.58, fltDecay: 0.24, fltSustain: 0.0, ampDecay: 0.34, ampSustain: 0.0, ampRelease: 0.3 }, ['cutoff', 0.42, 0.75]);
ov('Bandpass Wobble Bass', 'Bass', { osc1Pitch: -12, osc2Pitch: -12, osc2Saw: false, osc2Pulse: true, pw: 0.3, svfBandpass: true, cutoff: 0.3, resonance: 0.5, fltEnvAmt: 0.2, lfoRate: 0.52, lfoFltAmt: 0.48, lfoShape: 'tri', panSpread: 0.1, ampSustain: 0.95, ampRelease: 0.14 }, ['lfoRate', 0.52, 0.78]);
ov('Storm Front Riser', 'SFX & Perc', { osc1Saw: false, osc2Saw: true, osc2Pitch: -12, noiseLevel: 0.7, cutoff: 0.18, resonance: 0.55, fltEnvAmt: 0.78, fltAttack: 0.88, fltDecay: 0.7, fltSustain: 0.6, ampAttack: 0.7, ampSustain: 0.9, ampRelease: 0.7 }, ['resonance', 0.55, 0.9]);
ov('Octave Frost Strings', 'Pad', { osc2Pitch: 12, osc2Detune: 0.12, svfMorph: 0.72, cutoff: 0.32, resonance: 0.2, fltEnvAmt: 0.1, lfoRate: 0.46, lfoOscAmt: 0.02, ampAttack: 0.42, ampRelease: 0.6, panSpread: 0.8 }, ['svfMorph', 0.72, 0.3]);

// ---- CARP 26 -------------------------------------------------------------
const CA = {
  revision: 'rev1_4012', vco1Coarse: 0, vco1Fine: 0, vco1Wave: 0, vco1LfMode: false, vco2Coarse: 0, vco2Fine: 0.08, vco2Pw: 0.5,
  vco2FmAmt: 0, vco2Wave: 0, vco2Sync: false, vco3Coarse: -12, vco3Fine: -0.05, vco3Wave: 0, vco3LfMode: false, shRate: 0.4,
  shVcoMod: 0, shFilterMod: 0, noiseColor: 'white', vco1Level: 0.7, vco2Level: 0.55, vco3Level: 0.4, ringModLevel: 0,
  noiseLevel: 0, cutoff: 0.45, resonance: 0.3, vcfAdsrAmt: 0.45, vcfVco2Fm: 0, kbdTrack: 0.5, adsrAttack: 0.01,
  adsrDecay: 0.4, adsrSustain: 0.4, adsrRelease: 0.3, arAttack: 0.01, arRelease: 0.3, vcaSource: 'adsr', portamento: 0,
  springMix: 0.12, masterVol: 0.65, vcfDirect: 0, shSync: false,
};
function ca(name: string, category: string, over: Record<string, any>) {
  const params: Record<string, any> = { ...CA, ...over };
  const m = macro('carp2600', [['cutoff', Math.max(0, params.cutoff - 0.3), Math.min(1, params.cutoff + 0.45)], ['resonance', 0.05, 0.85]]);
  m.modRoutes.push(wheel('carp2600.cutoff', params.cutoff, Math.min(1, params.cutoff + 0.35)) as any);
  add('carp2600', name, category, params, m);
}
ca('Patch Bay Bass', 'Bass', { vco1Coarse: -12, vco2Coarse: -12, vco3Coarse: -24, cutoff: 0.3, resonance: 0.35, vcfAdsrAmt: 0.6, adsrDecay: 0.28, adsrSustain: 0.2, adsrRelease: 0.12, springMix: 0.03 });
ca('Sync Siren', 'Lead', { vco2Sync: true, vco2Coarse: 12, vco2FmAmt: 0.35, cutoff: 0.68, portamento: 0.2, springMix: 0.2 });
ca('Sample Hold Aviary', 'SFX & Perc', { shRate: 0.68, shVcoMod: 0.5, shFilterMod: 0.45, resonance: 0.6, adsrSustain: 0.8, springMix: 0.4 });
ca('Ring Anvil', 'Keys & Bells', { ringModLevel: 0.85, vco1Level: 0, vco2Level: 0, vco3Level: 0, vco2Coarse: 19, cutoff: 0.72, adsrDecay: 0.6, adsrSustain: 0, adsrRelease: 0.55, springMix: 0.32 });
ca('Tank Drone', 'SFX & Perc', { noiseColor: 'pink', noiseLevel: 0.3, vco3LfMode: true, shFilterMod: 0.2, cutoff: 0.28, resonance: 0.55, adsrAttack: 0.6, adsrSustain: 0.9, adsrRelease: 0.8, springMix: 0.6 });
ca('Hollow Solo', 'Lead', { vco2Wave: 2, vco2Pw: 0.3, vco1Level: 0.4, vco2Level: 0.7, cutoff: 0.52, portamento: 0.14, adsrAttack: 0.05, adsrSustain: 0.75, springMix: 0.18 });
