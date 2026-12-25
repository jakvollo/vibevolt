// West 259 series and short stabs / hits. Every patch ships two named macros and a mod wheel move.
import type { SynthPreset } from './presets.ts';

type Over = Record<string, any>;
// [parameter, amount in the parameter's own units]; the preset value is where the move starts.
export type Move = [string, number];
export type Macro = [string, ...Move[]];
type Bank = Record<string, SynthPreset[]>;

// Parameters whose range is not 0..1 (routes are stored normalised).
const RANGES: Record<string, [number, number]> = {
  modCoarse: [-24, 24], modFine: [-1, 1], lpgRes: [0, 0.95], f2ToFold: [-1, 1], f2ToFm: [-1, 1], f2ToPitch: [-1, 1],
  feedback: [0, 7], lfoPmd: [0, 99], vco2Fine: [-1, 1], fltEnvAmt: [-1, 1], vco1Pw: [0.05, 0.95], vco2Pw: [0.05, 0.95],
  osc2Detune: [-0.6, 0.6], pw: [0.05, 0.95], oscAPw: [0.05, 0.95], oscBPw: [0.05, 0.95], oscBFine: [-0.5, 0.5],
  pitchEnvDepth: [-1, 1], unisonDetune: [0, 1], mod1Amt: [-1, 1], mod3Amt: [-1, 1], bdBend: [-1, 1], sdBend: [-1, 1], ltBend: [-1, 1],
  lfoSpeed: [0, 99],
};
const rangeOf = (inst: string, key: string): [number, number] => {
  if (inst === 'xd7' && /^op\d\./.test(key)) return [0, 99];
  if (inst === 'xd7' && key === 'lfoPmd') return [0, 99];
  if (inst === 'modelv' && key === 'osc2Detune') return [-7, 7];
  return RANGES[key] ?? [0, 1];
};

export function patcher(out: Bank, inst: string, defaults: Over) {
  const norm = (key: string, v: number) => {
    const [lo, hi] = rangeOf(inst, key);
    return Math.round(((v - lo) / (hi - lo)) * 1000) / 1000;
  };
  return (name: string, category: string, over: Over, macros: Macro[], wheel: Move[], extra: Over = {}) => {
    const params: Over = { ...defaults, masterVol: 0.68, ...over };
    const base = (key: string) => {
      if (typeof params[key] !== 'number') throw new Error(`${name}: ${key} has no start value`);
      return params[key] as number;
    };
    const modRoutes: any[] = [];
    macros.forEach(([, ...moves], i) => {
      for (const [key, amt] of moves) {
        modRoutes.push({
          source: `macro${i + 1}`, target: `${inst}.${key}`, depth: Math.sign(amt), bipolar: true,
          min: norm(key, base(key) - Math.abs(amt)), max: norm(key, base(key) + Math.abs(amt)),
        });
      }
    });
    for (const [key, amt] of wheel) {
      modRoutes.push({
        source: 'modWheel', target: `${inst}.${key}`, depth: Math.sign(amt),
        min: norm(key, amt > 0 ? base(key) : base(key) + amt), max: norm(key, amt > 0 ? base(key) + amt : base(key)),
      });
    }
    (out[inst] ??= []).push({
      name, category: category as SynthPreset['category'], params, modRoutes,
      macros: macros.map(([label], i) => ({ id: i + 1, name: label, value: 0.5, visible: true, enabled: true })),
      ...extra,
    } as SynthPreset);
  };
}

const hall = (mix: number, decay = 0.6, model = 'hall_224') => ({ reverbEnabled: true, reverbModel: model, reverbMix: mix, reverbDecay: decay });
const echo = (mix: number, fb = 0.35) => ({ delayEnabled: true, delayModel: 'memory_van_vvd', delayMix: mix, delayFeedback: fb });
const fx = (...parts: Over[]) => ({ channelFx: Object.assign({}, ...parts) });

// Note values of the DECAY knob in BPM mode.
const T16 = 0.18, T8T = 0.25, T8 = 0.39, T4T = 0.46, D8 = 0.54, T4 = 0.61, T2 = 0.82, T1 = 0.96;

const WEST = {
  revision: 'wc259_1975', polyMode: 'poly', waveMorph: 0.2, foldTimbre: 0.35, foldSymmetry: 0.2, subLevel: 0.1,
  modMode: 'track', modWave: 'sine', modCoarse: 12, modFine: 0.02, fmIndex: 0.1, amAmt: 0, modToFold: 0,
  lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.05, lpgRes: 0.2, lpgDecay: 0.5, strikeAmt: 0.5,
  f1Attack: 0.01, f1Decay: 0.5, f1Curve: 0.55, f1Loop: false, f1Sync: false, f2Attack: 0.02, f2Decay: 0.4,
  f2Loop: false, f2Sync: false, f2ToFold: 0.3, f2ToFm: 0.1, f2ToPitch: 0, rndRate: 0.2, rndSmooth: 0.5,
  rndToFold: 0, rndToPitch: 0, glide: 0,
};

export function westPresets(): Bank {
  const out: Bank = {};
  const w = patcher(out, 'wc259', WEST);
  const loop = { f1Loop: true, f1Sync: true, polyMode: 'mono', f1Attack: 0.0 };

  // ---- Tempo loops -------------------------------------------------------
  w('Clockwork Fold Eighths', 'Arp & Seq', { ...loop, f1Decay: T8, lpgDecay: 0.26, f2Loop: true, f2Sync: true, f2Decay: T2, f2ToFold: 0.5 },
    [['TIMBRE', ['foldTimbre', 0.35]], ['SNAP', ['lpgDecay', 0.24]]], [['fmIndex', 0.45]], fx(echo(0.16)));
  w('Dotted Vactrol Gallop', 'Arp & Seq', { ...loop, f1Decay: D8, lpgDecay: 0.34, waveMorph: 0.55, strikeAmt: 0.75 },
    [['TIMBRE', ['foldTimbre', 0.3], ['foldSymmetry', 0.2]], ['BOUNCE', ['lpgOffset', 0.05], ['lpgRes', 0.2]]], [['fmIndex', 0.6]], fx(echo(0.22, 0.45)));
  w('Triplet Glass Rain', 'Arp & Seq', { ...loop, polyMode: 'poly', f1Decay: T8T, lpgDecay: 0.2, waveMorph: 0.05, modCoarse: 19, fmIndex: 0.26, f2ToFm: 0.2 },
    [['GLASS', ['fmIndex', 0.26]], ['DROPS', ['lpgDecay', 0.18]]], [['foldTimbre', 0.45]], fx(hall(0.26, 0.7)));
  w('Half Note Tide', 'Pad', { ...loop, polyMode: 'poly', f1Attack: 0.55, f1Decay: T2, lpgSpeed: 'slow', lpgDecay: 0.72, f2Loop: true, f2Sync: true, f2Decay: T1, f2ToFold: 0.42 },
    [['TIMBRE', ['foldTimbre', 0.3]], ['SWELL', ['lpgDecay', 0.25], ['lpgOffset', 0.05]]], [['amAmt', 0.5]], fx(hall(0.34, 0.8)));
  w('Sixteenth Circuit Chatter', 'Arp & Seq', { ...loop, f1Decay: T16, lpgDecay: 0.2, lpgSpeed: 'fast', rndRate: 0.55, rndToFold: 0.42, rndSmooth: 0.1 },
    [['CHAOS', ['rndToFold', 0.4], ['rndToPitch', 0.0]], ['TIMBRE', ['foldTimbre', 0.33]]], [['rndToPitch', 0.3]], fx(echo(0.14)));
  w('Polyrhythm Woodpeckers', 'Arp & Seq', { ...loop, f1Decay: T8T, f2Loop: true, f2Sync: true, f2Decay: D8, f2ToPitch: 0.2, lpgDecay: 0.24, waveMorph: 0.36, modWave: 'tri' },
    [['LEAP', ['f2ToPitch', 0.2]], ['WOOD', ['lpgDecay', 0.2], ['foldSymmetry', 0.2]]], [['f2ToFold', 0.6]], fx(hall(0.16, 0.45, 'vrs_room')));
  w('Quarter Pulse Sub', 'Bass', { ...loop, f1Decay: T4, subLevel: 0.75, foldTimbre: 0.18, lpgMode: 'both', lpgDecay: 0.46 },
    [['GRIT', ['foldTimbre', 0.18], ['fmIndex', 0.1]], ['PUMP', ['lpgDecay', 0.25]]], [['foldTimbre', 0.5]]);
  w('Broken Music Box', 'Arp & Seq', { ...loop, polyMode: 'poly', f1Decay: T4T, modCoarse: 16, amAmt: 0.45, lpgDecay: 0.4, rndToPitch: 0.04, rndRate: 0.3 },
    [['WARP', ['rndToPitch', 0.04], ['modFine', 0.15]], ['RING', ['amAmt', 0.35]]], [['fmIndex', 0.4]], fx(hall(0.3, 0.65, 'spring_tank_3')));

  // ---- Audio-rate FM and ring modulation ----------------------------------
  const audio = { modMode: 'audio', f1Decay: 0.72, lpgDecay: 0.66, lpgSpeed: 'slow' };
  w('Thru-Zero Choir Vowel', 'Pad', { ...audio, modCoarse: 7, fmIndex: 0.22, f1Attack: 0.45, lpgOffset: 0.16, foldTimbre: 0.28 },
    [['VOWEL', ['modCoarse', 7], ['fmIndex', 0.15]], ['TIMBRE', ['foldTimbre', 0.28]]], [['foldSymmetry', 0.6]], fx(hall(0.38, 0.82)));
  w('Rusted Bell Clusters', 'Keys & Bells', { ...audio, modCoarse: 17, modFine: 0.31, amAmt: 0.62, fmIndex: 0.18, f1Decay: 0.66, strikeAmt: 0.8 },
    [['METAL', ['amAmt', 0.35], ['modFine', 0.25]], ['RING OUT', ['lpgDecay', 0.3], ['f1Decay', 0.22]]], [['fmIndex', 0.55]], fx(hall(0.3, 0.75)));
  w('Ring Furnace Drone', 'SFX & Perc', { ...audio, modCoarse: -5, amAmt: 0.7, subLevel: 0.4, f1Loop: true, f1Attack: 0.6, f1Decay: 0.78, rndToFold: 0.3 },
    [['HEAT', ['foldTimbre', 0.34], ['rndToFold', 0.3]], ['PITCH', ['modCoarse', 9]]], [['fmIndex', 0.6]], fx(hall(0.3, 0.85, 'ambient_space')));
  w('Glass Throat Lead', 'Lead', { ...audio, polyMode: 'mono', modCoarse: 12, fmIndex: 0.24, f1Attack: 0.05, f1Decay: 0.8, lpgOffset: 0.3, glide: 0.1 },
    [['THROAT', ['fmIndex', 0.22], ['modFine', 0.08]], ['TIMBRE', ['foldTimbre', 0.33]]], [['modToFold', 0.6]], fx(echo(0.2), hall(0.16)));
  w('Copper Wire Growl', 'Bass', { ...audio, polyMode: 'mono', modCoarse: -12, modWave: 'saw', fmIndex: 0.3, subLevel: 0.6, f1Decay: 0.55, lpgDecay: 0.48 },
    [['GROWL', ['fmIndex', 0.28]], ['BITE', ['foldTimbre', 0.3], ['lpgRes', 0.2]]], [['amAmt', 0.6]]);
  w('Shattered Chime Keys', 'Keys & Bells', { ...audio, modCoarse: 22, modFine: 0.12, fmIndex: 0.34, lpgSpeed: 'med', f1Decay: 0.58, lpgDecay: 0.56 },
    [['SHARDS', ['fmIndex', 0.3], ['modCoarse', 4]], ['DECAY', ['lpgDecay', 0.3], ['f1Decay', 0.2]]], [['amAmt', 0.55]], fx(echo(0.18), hall(0.22)));

  // ---- Modulator as a slow oscillator --------------------------------------
  const lo = { modMode: 'lo', f1Decay: 0.8, f1Attack: 0.3, lpgSpeed: 'slow', lpgDecay: 0.7, lpgOffset: 0.2 };
  w('Tidal Timbre Pad', 'Pad', { ...lo, modCoarse: -12, modToFold: 0.5, waveMorph: 0.3, f1Attack: 0.55 },
    [['DEPTH', ['modToFold', 0.4]], ['SPEED', ['modCoarse', 12]]], [['amAmt', 0.45]], fx(hall(0.4, 0.82)));
  w('Breathing Reed Organ', 'Keys & Bells', { ...lo, modCoarse: 5, amAmt: 0.3, waveMorph: 0.7, foldTimbre: 0.14, f1Attack: 0.14, lpgOffset: 0.38 },
    [['BREATH', ['amAmt', 0.3]], ['REED', ['foldSymmetry', 0.45], ['foldTimbre', 0.14]]], [['modCoarse', 16]], fx(hall(0.2, 0.55)));
  w('Slow Siren Horizon', 'SFX & Perc', { ...lo, modCoarse: -19, fmIndex: 0.16, modWave: 'tri', f1Loop: true, f1Decay: 0.82 },
    [['RANGE', ['fmIndex', 0.16]], ['RATE', ['modCoarse', 5]]], [['foldTimbre', 0.55]], fx(echo(0.3, 0.55), hall(0.3, 0.85)));
  w('Lantern Tremolo Keys', 'Keys & Bells', { ...lo, modCoarse: 8, amAmt: 0.5, f1Attack: 0.01, f1Decay: 0.68, lpgSpeed: 'med', lpgDecay: 0.62, waveMorph: 0.1 },
    [['TREMOLO', ['amAmt', 0.45]], ['BRIGHT', ['foldTimbre', 0.33]]], [['modCoarse', 14]], fx(hall(0.24, 0.6, 'spring_tank_3')));

  // ---- Source of uncertainty ----------------------------------------------
  w('Dripping Cave Logic', 'Arp & Seq', { ...loop, f1Sync: false, f1Decay: 0.3, rndRate: 0.34, rndToPitch: 0.3, rndSmooth: 0.06, lpgDecay: 0.34, modCoarse: 19, fmIndex: 0.2 },
    [['SCATTER', ['rndToPitch', 0.22]], ['CAVE', ['lpgDecay', 0.25]]], [['rndToFold', 0.55]], fx(echo(0.3, 0.5), hall(0.36, 0.86)));
  w('Radio Static Garden', 'SFX & Perc', { rndRate: 0.66, rndToFold: 0.6, rndToPitch: 0.12, rndSmooth: 0.2, f1Loop: true, f1Attack: 0.2, f1Decay: 0.7, lpgOffset: 0.2, amAmt: 0.3 },
    [['STATIC', ['rndToFold', 0.35], ['amAmt', 0.3]], ['TUNING', ['rndToPitch', 0.12], ['rndRate', 0.3]]], [['fmIndex', 0.6]], fx(hall(0.3, 0.7, 'ambient_space')));
  w('Drunken Gamelan', 'Keys & Bells', { modCoarse: 14, modFine: 0.3, amAmt: 0.55, rndToPitch: 0.06, rndRate: 0.18, rndSmooth: 0.7, lpgDecay: 0.6, f1Decay: 0.62, strikeAmt: 0.7 },
    [['SWAY', ['rndToPitch', 0.06]], ['BRONZE', ['amAmt', 0.35], ['modFine', 0.2]]], [['fmIndex', 0.45]], fx(hall(0.28, 0.7)));
  w('Night Frogs Automaton', 'SFX & Perc', { ...loop, f1Sync: false, f1Decay: 0.2, f2Loop: true, f2Decay: 0.3, f2ToPitch: 0.3, rndRate: 0.45, rndToFold: 0.3, rndToPitch: 0.16, lpgDecay: 0.28, lpgRes: 0.5 },
    [['CROWD', ['f1Decay', 0.16]], ['CROAK', ['f2ToPitch', 0.25], ['lpgRes', 0.3]]], [['rndToPitch', 0.4]], fx(hall(0.34, 0.8, 'ambient_space')));

  // ---- Pads and drones with inverted function moves ------------------------
  const pad = { f1Attack: 0.58, f1Decay: 0.82, f2Attack: 0.62, f2Decay: 0.75, lpgSpeed: 'slow', lpgDecay: 0.76, lpgOffset: 0.2 };
  w('Inverted Bloom Pad', 'Pad', { ...pad, foldTimbre: 0.6, f2ToFold: -0.55, waveMorph: 0.25 },
    [['BLOOM', ['f2ToFold', 0.4]], ['TIMBRE', ['foldTimbre', 0.3]]], [['modToFold', 0.5]], fx(hall(0.42, 0.85)));
  w('Falling Pitch Mist', 'Pad', { ...pad, f2ToPitch: -0.08, f2Attack: 0.0, f2Decay: 0.55, rndToPitch: 0.015, rndRate: 0.12, subLevel: 0.3 },
    [['FALL', ['f2ToPitch', 0.08]], ['MIST', ['lpgOffset', 0.14], ['foldTimbre', 0.2]]], [['fmIndex', 0.4]], fx(echo(0.24, 0.5), hall(0.4, 0.85)));
  w('Hollow Glacier Drone', 'Pad', { ...pad, f1Loop: true, f2Loop: true, f2ToFold: -0.3, f2ToFm: -0.2, fmIndex: 0.3, modCoarse: 7, subLevel: 0.45, foldTimbre: 0.3 },
    [['ICE', ['fmIndex', 0.28]], ['HOLLOW', ['foldSymmetry', 0.2], ['foldTimbre', 0.28]]], [['amAmt', 0.6]], fx(hall(0.46, 0.9)));
  w('Reverse Fold Swell', 'Pad', { ...pad, f1Attack: 0.72, f2Attack: 0.68, f2ToFold: 0.66, foldTimbre: 0.12, strikeAmt: 0.2 },
    [['SWELL', ['f2ToFold', 0.34]], ['COLOR', ['foldSymmetry', 0.2], ['waveMorph', 0.2]]], [['fmIndex', 0.45]], fx(hall(0.36, 0.8, 'shimmer_verb')));
  w('Deep Harmonium Fold', 'Pad', { ...pad, polyMode: 'poly', f1Attack: 0.34, modCoarse: -12, fmIndex: 0.16, f2ToFm: -0.12, waveMorph: 0.62, subLevel: 0.55 },
    [['BELLOWS', ['lpgOffset', 0.14], ['lpgDecay', 0.2]], ['REEDS', ['foldTimbre', 0.33], ['waveMorph', 0.35]]], [['fmIndex', 0.55]], fx(hall(0.22, 0.6)));

  // ---- Brass ---------------------------------------------------------------
  const brass = { f1Attack: 0.14, f1Decay: 0.66, f2Attack: 0.2, f2Decay: 0.45, waveMorph: 0.45, lpgSpeed: 'med', lpgDecay: 0.52, lpgOffset: 0.22, f2ToFold: 0.34 };
  w('Folded Horn Section', 'Brass & Poly', { ...brass, modCoarse: 0, fmIndex: 0.12, waveMorph: 0.08 },
    [['BRASS', ['foldTimbre', 0.33], ['f2ToFold', 0.2]], ['ATTACK', ['f1Attack', 0.13], ['f2Attack', 0.18]]], [['fmIndex', 0.3]], fx(hall(0.2, 0.55)));
  w('Vactrol Fanfare', 'Brass & Poly', { ...brass, modCoarse: 7, amAmt: 0.22, waveMorph: 0.1, f2ToPitch: 0.012, f2Attack: 0.0, f2Decay: 0.25, lpgRes: 0.3 },
    [['FANFARE', ['foldTimbre', 0.33]], ['FIFTH', ['amAmt', 0.22], ['fmIndex', 0.1]]], [['modToFold', 0.45]], fx(hall(0.18, 0.5, 'plate_140')));
  w('Nasal Court Brass', 'Brass & Poly', { ...brass, foldSymmetry: 0.66, waveMorph: 0.1, lpgMode: 'lpf', lpgRes: 0.5, fmIndex: 0.14 },
    [['NASAL', ['foldSymmetry', 0.25], ['lpgRes', 0.3]], ['TIMBRE', ['foldTimbre', 0.33]]], [['foldTimbre', 0.55]], fx(hall(0.14, 0.45, 'vrs_room')));
  w('Soft Flugel Fold', 'Brass & Poly', { ...brass, f1Attack: 0.24, waveMorph: 0.18, foldTimbre: 0.22, f2ToFold: 0.2, subLevel: 0.2, lpgSpeed: 'slow' },
    [['WARMTH', ['foldTimbre', 0.22], ['subLevel', 0.2]], ['OPEN', ['lpgOffset', 0.18], ['lpgDecay', 0.2]]], [['foldTimbre', 0.45]], fx(hall(0.26, 0.65)));

  // ---- Leads ----------------------------------------------------------------
  const solo = { polyMode: 'mono', f1Attack: 0.06, f1Decay: 0.82, lpgOffset: 0.36, lpgDecay: 0.62, glide: 0.14 };
  w('Silver Theremin Fold', 'Lead', { ...solo, glide: 0.42, waveMorph: 0.0, foldTimbre: 0.16, f1Attack: 0.2, rndToPitch: 0.008, rndRate: 0.4, rndSmooth: 0.8 },
    [['SHIMMER', ['rndToPitch', 0.008], ['foldSymmetry', 0.2]], ['TIMBRE', ['foldTimbre', 0.16]]], [['foldTimbre', 0.55]], fx(echo(0.24), hall(0.28)));
  w('Biting Timbre Lead', 'Lead', { ...solo, waveMorph: 0.6, foldTimbre: 0.42, foldSymmetry: 0.34, revision: 'wc259_hot', modCoarse: 0, fmIndex: 0.14 },
    [['BITE', ['foldTimbre', 0.42]], ['EDGE', ['foldSymmetry', 0.34], ['lpgRes', 0.4]]], [['fmIndex', 0.55]], fx(echo(0.18)));
  w('Singing Sine Morph', 'Lead', { ...solo, waveMorph: 0.3, foldTimbre: 0.26, f2Loop: true, f2Decay: 0.5, f2ToFold: 0.16, subLevel: 0.25 },
    [['MORPH', ['waveMorph', 0.3]], ['VOICE', ['f2ToFold', 0.16], ['foldTimbre', 0.24]]], [['modToFold', 0.6]], fx(hall(0.24, 0.6)));
  w('Unison Saw-Fold Solo', 'Lead', { ...solo, polyMode: 'unison', waveMorph: 0.76, foldTimbre: 0.4, subLevel: 0.35, modWave: 'saw', modCoarse: 0, fmIndex: 0.08 },
    [['FOLD', ['foldTimbre', 0.35]], ['SNARL', ['fmIndex', 0.08], ['foldSymmetry', 0.2]]], [['amAmt', 0.8]], fx(echo(0.16), hall(0.18)));

  // ---- Basses ---------------------------------------------------------------
  const bass = { polyMode: 'mono', f1Decay: 0.52, lpgDecay: 0.44, subLevel: 0.6, modCoarse: -12 };
  w('Knotted Rubber Bass', 'Bass', { ...bass, waveMorph: 0.4, foldTimbre: 0.36, lpgRes: 0.45, f2ToFold: 0.4, f2Decay: 0.24 },
    [['KNOT', ['foldTimbre', 0.33]], ['LENGTH', ['lpgDecay', 0.3], ['f1Decay', 0.24]]], [['fmIndex', 0.4]]);
  w('Sub Anvil Bass', 'Bass', { ...bass, subLevel: 0.8, strikeAmt: 0.9, foldTimbre: 0.22, fmIndex: 0.18, f2Attack: 0.0, f2Decay: 0.14, f2ToFm: 0.36 },
    [['ANVIL', ['f2ToFm', 0.32]], ['WEIGHT', ['subLevel', 0.2], ['foldTimbre', 0.2]]], [['foldTimbre', 0.5]]);
  w('Talking Gate Bass', 'Bass', { ...bass, lpgMode: 'lpf', lpgRes: 0.62, f2Loop: true, f2Decay: 0.32, f2ToFold: 0.45, waveMorph: 0.66 },
    [['MOUTH', ['lpgRes', 0.3], ['f2ToFold', 0.35]], ['CHATTER', ['f2Decay', 0.24]]], [['lpgOffset', 0.35]]);

  // ---- Stabs and hits -------------------------------------------------------
  const stab = { f1Attack: 0.0, f1Decay: 0.3, f1Curve: 0.6, f2Attack: 0.0, f2Decay: 0.2, lpgSpeed: 'fast', lpgDecay: 0.28, strikeAmt: 0.85, lpgOffset: 0.0 };
  const short = (t: string, a: number): Macro => [t, ['lpgDecay', a], ['f1Decay', a]];
  w('Anvil Fold Hit', 'SFX & Perc', { ...stab, foldTimbre: 0.75, amAmt: 0.6, modCoarse: 17, modFine: 0.27, f2ToFm: 0.4, revision: 'wc259_hot' },
    [['METAL', ['amAmt', 0.35], ['modCoarse', 5]], short('LENGTH', 0.16)], [['fmIndex', 0.6]], fx(hall(0.12, 0.3, 'plate_140')));
  w('Glass Strike Stab', 'Keys & Bells', { ...stab, waveMorph: 0.05, modCoarse: 19, fmIndex: 0.4, f2ToFm: 0.3, foldTimbre: 0.4 },
    [['GLASS', ['fmIndex', 0.35]], short('LENGTH', 0.18)], [['foldTimbre', 0.55]], fx(hall(0.16, 0.4)));
  w('Minor Ring Stab', 'Brass & Poly', { ...stab, modCoarse: 3, modFine: 0.0, amAmt: 0.66, waveMorph: 0.55, foldTimbre: 0.34, subLevel: 0.25 },
    [['CHORD', ['amAmt', 0.3], ['foldTimbre', 0.25]], short('LENGTH', 0.18)], [['modCoarse', 4]], fx(hall(0.14, 0.35, 'plate_140')));
  w('Wooden Rim Knock', 'SFX & Perc', { ...stab, f1Decay: 0.16, lpgDecay: 0.14, waveMorph: 0.08, modWave: 'tri', modCoarse: 19, fmIndex: 0.2, lpgRes: 0.5, foldTimbre: 0.15 },
    [['WOOD', ['lpgRes', 0.35], ['fmIndex', 0.2]], short('LENGTH', 0.1)], [['foldTimbre', 0.6]], fx(hall(0.1, 0.25, 'vrs_room')));
  w('FM Shrapnel Hit', 'SFX & Perc', { ...stab, modMode: 'audio', modCoarse: 22, fmIndex: 0.62, foldTimbre: 0.5, rndToFold: 0.4, rndRate: 0.7, rndSmooth: 0.05 },
    [['SHRAPNEL', ['fmIndex', 0.35], ['rndToFold', 0.35]], short('LENGTH', 0.16)], [['foldSymmetry', 0.7]], fx(hall(0.14, 0.35)));
  w('Vactrol Fifth Stab', 'Brass & Poly', { ...stab, f1Decay: 0.34, lpgDecay: 0.34, waveMorph: 0.1, modCoarse: 7, modFine: 0.0, amAmt: 0.45, modWave: 'saw', foldTimbre: 0.3, f2ToFold: 0.4, subLevel: 0.3 },
    [['BITE', ['foldTimbre', 0.28], ['f2ToFold', 0.3]], short('LENGTH', 0.2)], [['fmIndex', 0.35]], fx(echo(0.14, 0.3), hall(0.14, 0.4)));
  w('Laser Splash Hit', 'SFX & Perc', { ...stab, f2ToPitch: 0.6, f2Decay: 0.16, fmIndex: 0.3, foldTimbre: 0.4, lpgRes: 0.45 },
    [['ZAP', ['f2ToPitch', 0.35]], short('LENGTH', 0.18)], [['f2ToFm', 0.6]], fx(echo(0.22, 0.45)));
  w('Thunder Sub Hit', 'Bass', { ...stab, f1Decay: 0.4, lpgDecay: 0.42, subLevel: 0.82, modCoarse: -12, fmIndex: 0.26, f2ToFm: 0.4, f2ToPitch: 0.06, foldTimbre: 0.45 },
    [['THUNDER', ['fmIndex', 0.26], ['foldTimbre', 0.3]], short('LENGTH', 0.22)], [['amAmt', 0.45]]);
  w('Tin Roof Stab', 'SFX & Perc', { ...stab, modMode: 'audio', modCoarse: 11, modFine: 0.38, amAmt: 0.72, waveMorph: 0.1, foldSymmetry: 0.6 },
    [['TIN', ['modFine', 0.3], ['foldSymmetry', 0.25]], short('LENGTH', 0.16)], [['fmIndex', 0.6]], fx(hall(0.18, 0.4, 'spring_tank_3')));
  w('Harmonic Spark', 'Keys & Bells', { ...stab, f1Decay: 0.24, lpgDecay: 0.24, waveMorph: 0.0, foldTimbre: 0.62, foldSymmetry: 0.45, f2ToFold: 0.36, fmIndex: 0.0, modCoarse: 12 },
    [['SPARK', ['foldTimbre', 0.3]], short('LENGTH', 0.16)], [['foldSymmetry', 0.45]], fx(echo(0.16), hall(0.16, 0.45)));

  return out;
}
